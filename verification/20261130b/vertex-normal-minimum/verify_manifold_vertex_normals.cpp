#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include "impl.h"
#ifdef USE_TBB
#include <oneapi/tbb/global_control.h>
#endif

using namespace manifold;
struct State {
  std::vector<char> bytes;
  void Add(const void* data, size_t count) {
    const auto* p = static_cast<const char*>(data);
    bytes.insert(bytes.end(), p, p + count);
  }
  template <typename T> void Vector(const T* data, size_t size) {
    const uint64_t count = size;
    Add(&count, sizeof(count));
    if (size) Add(data, size * sizeof(T));
  }
  template <typename T> void Vector(const std::vector<T>& v) { Vector(v.data(), v.size()); }
  void Mesh(const MeshGL64& m) {
    Add(&m.numProp, sizeof(m.numProp));
    Vector(m.vertProperties); Vector(m.triVerts); Vector(m.mergeFromVert);
    Vector(m.mergeToVert); Vector(m.runIndex); Vector(m.runOriginalID);
    Vector(m.runTransform); Vector(m.runFlags); Vector(m.faceID); Vector(m.halfedgeTangent);
  }
};

int main(int argc, char** argv) {
  if (argc < 3) return 1;
  const int threads = std::stoi(argv[1]);
  const std::string prefix = argv[2];
#ifdef USE_TBB
  tbb::global_control limit(tbb::global_control::max_allowed_parallelism, threads);
#else
  if (threads != 1) return 2;
#endif
  const Manifold sphere = Manifold::Sphere(1, {256});
  const Manifold small = Manifold::Sphere(1, {64});
  const Manifold cone = Manifold::Cylinder(1, 1, 0, {4096});
  const Manifold cube = Manifold::Cube({1, 1, 1}, true);
  const std::vector<std::pair<std::string, Manifold>> cases = {
      {"small_sphere", small}, {"large_sphere", sphere}, {"high_valence_cone", cone},
      {"cube", cube}, {"property_sphere", sphere.CalculateNormals()},
      {"two_spheres", sphere + sphere.Translate({3, 0, 0})},
  };
  std::cout << "[";
  bool first = true;
  for (const auto& item : cases) {
    const MeshGL64 input = item.second.GetMeshGL64();
    for (const bool warp : {false, true}) {
      const auto name = item.first + (warp ? "_warp" : "_import");
      State reference;
      std::shared_ptr<Manifold::Impl> last;
      for (int repeat = 0; repeat < 8; ++repeat) {
        auto impl = std::make_shared<Manifold::Impl>(input);
        if (warp) impl->WarpBatch([](VecView<vec3> positions) {
          for (auto& p : positions) p.z += 0.08 * std::sin(3*p.x) * std::cos(2*p.y);
        });
        if (impl->status_ != Manifold::Error::NoError) return 3;
        State state;
        state.Vector(impl->vertPos_.data(), impl->vertPos_.size());
        state.Vector(impl->vertNormal_.data(), impl->vertNormal_.size());
        state.Vector(impl->faceNormal_.data(), impl->faceNormal_.size());
        if (repeat == 0) reference = state;
        else if (state.bytes != reference.bytes) return 4;
        last = std::move(impl);
      }
      // The real internal constructor and WarpBatch above expose the temporary
      // vertex-normal state for byte comparison. Then exercise it through a
      // public Boolean followed by a complete public export.
      const Manifold model = Manifold::FromImpl(last);
      const Manifold cut = model - cube.Scale({0.8, 1.2, 1.3}).Rotate(13, 17, 23);
      if (cut.Status() != Manifold::Error::NoError) return 5;
      reference.Mesh(model.GetMeshGL64());
      reference.Mesh(cut.GetMeshGL64());
      std::ofstream output(prefix + "-" + name + ".bin", std::ios::binary);
      output.write(reference.bytes.data(), reference.bytes.size());
      if (!first) std::cout << ',';
      first = false;
      std::cout << "{\"name\":\"" << name << "\",\"normal_repetitions\":8,\"vertices\":"
                << last->NumVert() << ",\"triangles\":" << last->NumTri()
                << ",\"boolean_triangles\":" << cut.NumTri()
                << ",\"serialized_bytes\":" << reference.bytes.size() << '}';
      std::cout.flush();
    }
  }
  std::cout << "]\n";
}
