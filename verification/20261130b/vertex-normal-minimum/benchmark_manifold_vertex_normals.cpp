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
#ifdef USE_TBB
#include <oneapi/tbb/global_control.h>
#include <oneapi/tbb/info.h>
#endif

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
struct NormalCase { std::string name; int segments, operation; };
Manifold Input(const NormalCase& c) {
  if (c.operation >= 3) return Manifold::Cylinder(1, 1, 0, {c.segments});
  return c.segments == 0 ? Manifold::Cube() : Manifold::Sphere(1, {c.segments});
}
int main(int argc, char** argv) {
  const int repetitions = argc > 1 ? std::stoi(argv[1]) : 11;
  const int threads = argc > 2 ? std::stoi(argv[2]) : 1;
  const std::string dumpPrefix = argc > 3 ? argv[3] : "";
#ifdef USE_TBB
  tbb::global_control limit(tbb::global_control::max_allowed_parallelism, threads);
#else
  if (threads != 1) return 8;
#endif
  const std::vector<NormalCase> cases = {
    {"import_sphere_64", 64, 0}, {"import_sphere_128", 128, 0},
    {"import_sphere_256", 256, 0}, {"import_sphere_512", 512, 0},
    {"warp_sphere_64", 64, 1}, {"warp_sphere_128", 128, 1},
    {"warp_sphere_256", 256, 1}, {"warp_sphere_512", 512, 1},
    {"import_cube", 0, 0}, {"warp_cube", 0, 1},
    {"export_sphere_128_control", 128, 2},
    {"import_cone_4096", 4096, 3}, {"warp_cone_4096", 4096, 4},
  };
  std::cout << std::setprecision(17) << "[\n";
  bool first = true;
  for (const auto& c : cases) {
    const Manifold model = Input(c);
    const auto input = model.GetMeshGL64();
    const auto inputHash = Hash(input);
    auto calculate = [&] {
      if (c.operation == 0 || c.operation == 3) return Manifold(input);
      if (c.operation == 1 || c.operation == 4) return model.WarpBatch([](VecView<vec3> vertices) {
        for (auto& point : vertices) {
          point.z += 0.08 * std::sin(3 * point.x) * std::cos(2 * point.y);
        }
      });
      return model;
    };
    auto work = [&] {
      auto output = calculate();
      if (output.Status() != Manifold::Error::NoError) std::exit(2);
      if (c.operation == 2) output.GetMeshGL64();
      return output;
    };
    for (int i = 0; i < 2; ++i) work();
    std::vector<double> samples, cpuSamples;
    Manifold result;
    uint64_t outputHash = 0;
    for (int i = 0; i < repetitions; ++i) {
      const auto cpuStart = ThreadTime();
      const auto start = Clock::now();
      result = work();
      const auto stop = Clock::now();
      const auto cpuStop = ThreadTime();
      samples.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
      cpuSamples.push_back(double(cpuStop - cpuStart) / 1000);
      const auto exported = result.GetMeshGL64();
      if (i && Hash(exported) != outputHash) std::exit(3);
      outputHash = Hash(exported);
    }
    const auto output = result.GetMeshGL64();
    if (Hash(model.GetMeshGL64()) != inputHash) std::exit(4);
    if (!dumpPrefix.empty()) Dump(dumpPrefix + "-" + c.name + ".bin", output);
    std::sort(samples.begin(), samples.end());
    std::sort(cpuSamples.begin(), cpuSamples.end());
    if (!first) std::cout << ",\n";
    first = false;
    std::cout << "{\"name\":\"" << c.name << "\",\"threads\":" << threads
              << ",\"triangles\":" << output.NumTri() << ",\"vertices\":" << output.NumVert()
              << ",\"input_hash\":\"" << inputHash << "\",\"output_hash\":\"" << outputHash
              << "\",\"median_us\":" << samples[samples.size()/2]
              << ",\"median_calling_thread_cpu_us\":" << cpuSamples[cpuSamples.size()/2]
              << ",\"samples_us\":[";
    for (size_t i = 0; i < samples.size(); ++i) { if (i) std::cout << ','; std::cout << samples[i]; }
    std::cout << "],\"samples_calling_thread_cpu_us\":[";
    for (size_t i = 0; i < cpuSamples.size(); ++i) { if (i) std::cout << ','; std::cout << cpuSamples[i]; }
    std::cout << "]}";
    std::cout.flush();
  }
  std::cout << "\n]\n";
}
