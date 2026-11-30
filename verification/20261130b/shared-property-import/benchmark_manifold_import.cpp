#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <fstream>
#include <limits>
#include <new>
#include <string>
#include <vector>
#include "manifold/manifold.h"

using namespace manifold;
using Clock = std::chrono::steady_clock;
static bool trackAllocations = false;
static size_t newCalls = 0, requestedBytes = 0;
static size_t mallocCalls = 0, requestedMallocBytes = 0;
#ifdef TRACK_MALLOC
extern "C" void* __libc_malloc(size_t);
extern "C" void* __libc_calloc(size_t, size_t);
extern "C" void* __libc_realloc(void*, size_t);
extern "C" void* malloc(size_t n) {
  if (trackAllocations) { ++mallocCalls; requestedMallocBytes += n; }
  return __libc_malloc(n);
}
extern "C" void* calloc(size_t n, size_t size) {
  if (trackAllocations) { ++mallocCalls; requestedMallocBytes += n * size; }
  return __libc_calloc(n, size);
}
extern "C" void* realloc(void* p, size_t n) {
  if (trackAllocations) { ++mallocCalls; requestedMallocBytes += n; }
  return __libc_realloc(p, n);
}
#endif
void* operator new(size_t n) {
  if (trackAllocations) { ++newCalls; requestedBytes += n; }
  if (void* p = std::malloc(n ? n : 1)) return p;
  throw std::bad_alloc();
}
void* operator new[](size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete[](void* p, size_t) noexcept { std::free(p); }

struct Hasher {
  uint64_t value = 1469598103934665603ULL;
  void Bytes(const void* data, size_t size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < size; ++i) { value ^= bytes[i]; value *= 1099511628211ULL; }
  }
  template <typename T> void Add(const std::vector<T>& data) {
    const uint64_t size = data.size();
    Bytes(&size, sizeof(size));
    Bytes(data.data(), data.size() * sizeof(T));
  }
};
template <typename Mesh> uint64_t Hash(const Mesh& mesh) {
  Hasher h;
  h.Bytes(&mesh.numProp, sizeof(mesh.numProp));
  h.Add(mesh.vertProperties); h.Add(mesh.triVerts);
  h.Add(mesh.mergeFromVert); h.Add(mesh.mergeToVert);
  h.Add(mesh.runIndex); h.Add(mesh.runOriginalID); h.Add(mesh.runTransform);
  h.Add(mesh.runFlags); h.Add(mesh.faceID); h.Add(mesh.halfedgeTangent);
  return h.value;
}
template <typename T> void Write(std::ofstream& out, const std::vector<T>& data) {
  const uint64_t size = data.size();
  out.write(reinterpret_cast<const char*>(&size), sizeof(size));
  out.write(reinterpret_cast<const char*>(data.data()), data.size() * sizeof(T));
}
void Dump(const std::string& path, const MeshGL64& mesh) {
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(&mesh.numProp), sizeof(mesh.numProp));
  Write(out, mesh.vertProperties); Write(out, mesh.triVerts);
  Write(out, mesh.mergeFromVert); Write(out, mesh.mergeToVert);
  Write(out, mesh.runIndex); Write(out, mesh.runOriginalID); Write(out, mesh.runTransform);
  Write(out, mesh.runFlags); Write(out, mesh.faceID); Write(out, mesh.halfedgeTangent);
}
uint64_t ThreadTime() {
  timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return uint64_t(t.tv_sec) * 1000000000ULL + t.tv_nsec;
}
struct Case {
  std::string name;
  int segments, mode, precision;
};
Manifold Build(const Case& c) {
  Manifold model = c.segments ? Manifold::Sphere(1, {c.segments}) : Manifold::Cube();
  if (c.mode == 0) return model;
  if (c.mode == 1 || c.mode == 3 || c.mode == 4 || c.mode == 5)
    model = model.CalculateNormals(c.mode == 3 ? 0 : 180);
  if (c.mode == 2 || c.mode == 6 || c.mode == 7 || c.mode == 8)
    model = model.SetProperties(3, [](double* color, vec3 p, const double*) {
      color[0] = (p.x + 1) / 2; color[1] = (p.y + 1) / 2; color[2] = (p.z + 1) / 2;
    });
  if (c.mode == 5)
    return Manifold::BatchBoolean({model, model.Translate({0.75, 0.1, 0.2})}, OpType::Add);
  return model;
}
template <typename Mesh> Mesh Modify(Mesh mesh, int mode) {
  if (mode == 4) {
    // A valid triangle soup with explicit geometric merge relationships and
    // identical attributes: this must still run the property deduplication.
    auto original = mesh;
    mesh.vertProperties.clear(); mesh.mergeFromVert.clear(); mesh.mergeToVert.clear();
    std::vector<size_t> first(original.NumVert(), std::numeric_limits<size_t>::max());
    for (size_t corner = 0; corner < original.triVerts.size(); ++corner) {
      const size_t v = original.triVerts[corner];
      mesh.vertProperties.insert(mesh.vertProperties.end(),
          original.vertProperties.begin() + original.numProp * v,
          original.vertProperties.begin() + original.numProp * (v + 1));
      mesh.triVerts[corner] = corner;
      if (first[v] == std::numeric_limits<size_t>::max()) first[v] = corner;
      else { mesh.mergeFromVert.push_back(corner); mesh.mergeToVert.push_back(first[v]); }
    }
  }
  if (mode == 6) {
    // Unreferenced input attribute vertices must still be removed after the
    // skipped deduplication; they are not part of the topology precheck.
    const auto extra = mesh.vertProperties;
    mesh.vertProperties.insert(mesh.vertProperties.end(), extra.begin(), extra.end());
  }
  if (mode == 7 || mode == 8) {
    const size_t start = mode == 7 ? 0 : mesh.triVerts.size() - 3;
    const auto original = mesh.vertProperties;
    for (size_t corner = start; corner < start + 3; ++corner) {
      const size_t v = mesh.triVerts[corner], duplicate = mesh.NumVert();
      mesh.vertProperties.insert(mesh.vertProperties.end(),
          original.begin() + mesh.numProp * v,
          original.begin() + mesh.numProp * (v + 1));
      mesh.vertProperties[mesh.numProp * duplicate + 3] += 0.25;
      mesh.mergeFromVert.push_back(duplicate); mesh.mergeToVert.push_back(v);
      mesh.triVerts[corner] = duplicate;
    }
  }
  return mesh;
}
template <typename Mesh> void Run(const Case& c, const Mesh& input, int repetitions,
                                 bool& first, const std::string& dumpPrefix) {
  const auto inputHash = Hash(input);
  for (int i = 0; i < 2; ++i) {
    const Manifold warm(input);
    if (warm.Status() != Manifold::Error::NoError) std::exit(2);
  }
  std::vector<double> samples, cpuSamples;
  uint64_t outputHash = 0;
  size_t vertices = 0, triangles = 0;
  double volume = 0, area = 0;
  for (int i = 0; i < repetitions; ++i) {
    const auto cpuStart = ThreadTime();
    const auto start = Clock::now();
    const Manifold imported(input);
    const auto status = imported.Status();
    const auto stop = Clock::now();
    const auto cpuStop = ThreadTime();
    if (status != Manifold::Error::NoError) std::exit(3);
    samples.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    cpuSamples.push_back(double(cpuStop - cpuStart) / 1000);
    const MeshGL64 output = imported.GetMeshGL64();
    if (i == 0 && !dumpPrefix.empty()) Dump(dumpPrefix + "-" + c.name + ".bin", output);
    const auto hash = Hash(output);
    if (i && hash != outputHash) std::exit(4);
    outputHash = hash;
    vertices = output.NumVert(); triangles = output.NumTri();
    volume = imported.Volume(); area = imported.SurfaceArea();
  }
  newCalls = requestedBytes = mallocCalls = requestedMallocBytes = 0;
  trackAllocations = true;
  const Manifold allocationSample(input);
  const auto allocationStatus = allocationSample.Status();
  trackAllocations = false;
  if (allocationStatus != Manifold::Error::NoError || Hash(input) != inputHash) std::exit(5);
  const size_t calls = newCalls, bytes = requestedBytes;
  const size_t totalCalls = mallocCalls, totalBytes = requestedMallocBytes;
  if (Hash(allocationSample.GetMeshGL64()) != outputHash) std::exit(6);
  std::sort(samples.begin(), samples.end());
  std::sort(cpuSamples.begin(), cpuSamples.end());
  if (!first) std::cout << ",\n";
  first = false;
  std::cout << "{\"name\":\"" << c.name << "\",\"precision\":" << c.precision
            << ",\"input_vertices\":" << input.NumVert()
            << ",\"input_triangles\":" << input.NumTri()
            << ",\"num_properties\":" << input.numProp
            << ",\"input_hash\":\"" << inputHash << "\",\"output_hash\":\"" << outputHash
            << "\",\"output_vertices\":" << vertices << ",\"output_triangles\":" << triangles
            << ",\"volume\":" << volume << ",\"area\":" << area
            << ",\"median_us\":" << samples[samples.size()/2]
            << ",\"median_cpu_us\":" << cpuSamples[cpuSamples.size()/2]
            << ",\"new_calls\":" << calls << ",\"requested_new_bytes\":" << bytes
            << ",\"malloc_calls\":" << totalCalls << ",\"requested_malloc_bytes\":" << totalBytes
            << ",\"samples_us\":[";
  for (size_t i = 0; i < samples.size(); ++i) { if (i) std::cout << ','; std::cout << samples[i]; }
  std::cout << "],\"samples_cpu_us\":[";
  for (size_t i = 0; i < cpuSamples.size(); ++i) { if (i) std::cout << ','; std::cout << cpuSamples[i]; }
  std::cout << "]}";
  std::cout.flush();
}
int main(int argc, char** argv) {
  const int repetitions = argc > 1 ? std::stoi(argv[1]) : 11;
  const std::string dumpPrefix = argc > 2 ? argv[2] : "";
  const std::vector<Case> cases = {
    {"smooth_normals_sphere_64", 64, 1, 64},
    {"smooth_normals_sphere_128", 128, 1, 64},
    {"smooth_normals_sphere_256", 256, 1, 64},
    {"smooth_normals_sphere_256_float", 256, 1, 32},
    {"colors_sphere_64", 64, 2, 64},
    {"colors_sphere_256", 256, 2, 64},
    {"colors_cube", 0, 2, 64},
    {"no_properties_sphere_256", 256, 0, 64},
    {"no_properties_cube", 0, 0, 64},
    {"faceted_normals_sphere_128", 128, 3, 64},
    {"faceted_normals_cube", 0, 3, 64},
    {"equal_attributes_soup_128", 128, 4, 64},
    {"equal_attributes_soup_128_float", 128, 4, 32},
    {"mixed_run_union_64", 64, 5, 64},
    {"unused_color_vertices_128", 128, 6, 64},
    {"first_triangle_color_seam_256", 256, 7, 64},
    {"last_triangle_color_seam_256", 256, 8, 64},
  };
  std::cout << std::setprecision(17) << "[\n";
  bool first = true;
  for (const auto& c : cases) {
    const auto model = Build(c);
    if (c.precision == 32) Run(c, Modify(model.GetMeshGL(), c.mode), repetitions, first, dumpPrefix);
    else Run(c, Modify(model.GetMeshGL64(), c.mode), repetitions, first, dumpPrefix);
  }
  std::cout << "\n]\n";
}
