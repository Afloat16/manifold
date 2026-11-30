#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <functional>
#include <iomanip>
#include <iostream>
#include <string>
#include <sys/resource.h>
#include <vector>

#include "manifold/manifold.h"

using namespace manifold;
using Clock = std::chrono::steady_clock;

struct Hasher {
  uint64_t value = 1469598103934665603ULL;
  void Bytes(const void* data, size_t size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < size; ++i) {
      value ^= bytes[i];
      value *= 1099511628211ULL;
    }
  }
  template <typename T> void Add(const std::vector<T>& data) {
    const uint64_t size = data.size();
    Bytes(&size, sizeof(size));
    Bytes(data.data(), data.size() * sizeof(T));
  }
};

uint64_t GeometryHash(const MeshGL64& mesh) {
  Hasher h;
  h.Bytes(&mesh.numProp, sizeof(mesh.numProp));
  h.Add(mesh.vertProperties);
  h.Add(mesh.triVerts);
  h.Add(mesh.mergeFromVert);
  h.Add(mesh.mergeToVert);
  h.Add(mesh.runIndex);
  h.Add(mesh.runOriginalID);
  h.Add(mesh.runTransform);
  h.Add(mesh.runFlags);
  h.Add(mesh.faceID);
  return h.value;
}

uint64_t TangentHash(const MeshGL64& mesh) {
  Hasher h;
  h.Add(mesh.halfedgeTangent);
  return h.value;
}

uint64_t ThreadTime() {
  timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return uint64_t(t.tv_sec) * 1000000000ULL + t.tv_nsec;
}

long PeakRSS() {
  rusage usage{};
  getrusage(RUSAGE_SELF, &usage);
  return usage.ru_maxrss;
}

struct Case {
  std::string name;
  int count;
  int segments;
  int mode;  // 0 faceted spheres, 1 smooth spheres, 2 mixed, 3 cubes, 4 overlapping cubes
};

std::vector<Manifold> Build(const Case& c) {
  Manifold plain = c.mode >= 3 ? Manifold::Cube() : Manifold::Sphere(1, {c.segments});
  Manifold smooth = c.mode == 1 || c.mode == 2
                        ? plain.CalculateNormals(180).SmoothByNormals()
                        : Manifold();
  std::vector<Manifold> parts;
  for (int i = 0; i < c.count; ++i) {
    const bool useSmooth = c.mode == 1 || (c.mode == 2 && i % 2 == 0);
    parts.push_back((useSmooth ? smooth : plain)
                        .Rotate(7, 13, 5)
                        .Translate({(c.mode == 4 ? 0.3 : 4.0) * i, 0, 0}));
  }
  return parts;
}

int main(int argc, char** argv) {
  const bool memory = argc > 1 && std::string(argv[1]) == "memory";
  const int repetitions = memory ? 1 : (argc > 1 ? std::stoi(argv[1]) : 11);
  const std::vector<Case> cases = {
      {"plain_two_spheres_32", 2, 32, 0},
      {"plain_eight_spheres_64", 8, 64, 0},
      {"plain_eight_spheres_128", 8, 128, 0},
      {"plain_32_spheres_64", 32, 64, 0},
      {"smooth_eight_spheres_64", 8, 64, 1},
      {"mixed_eight_spheres_64", 8, 64, 2},
      {"plain_four_cubes", 4, 0, 3},
      {"plain_128_cubes", 128, 0, 3},
      {"overlapping_four_cubes", 4, 0, 4},
      {"single_sphere_64", 1, 64, 0},
      {"empty", 0, 32, 0},
  };
  std::cout << std::setprecision(17) << "[\n";
  bool first = true;
  for (const auto& c : cases) {
    if (memory && (argc < 3 || c.name != argv[2])) continue;
    const auto parts = Build(c);
    std::vector<uint64_t> inputGeometry, inputTangents;
    size_t inputTriangles = 0;
    bool inputsHaveTangents = false;
    for (const auto& part : parts) {
      const auto mesh = part.GetMeshGL64();
      inputGeometry.push_back(GeometryHash(mesh));
      inputTangents.push_back(TangentHash(mesh));
      inputTriangles += mesh.NumTri();
      inputsHaveTangents |= !mesh.halfedgeTangent.empty();
    }
    // Resolve input transforms outside timing; each measured call constructs
    // and evaluates a fresh public batch union and exports its full MeshGL64.
    const long inputPeak = PeakRSS();
    auto calculate = [&] {
      return Manifold::BatchBoolean(parts, OpType::Add).GetMeshGL64();
    };
    if (!memory) for (int i = 0; i < 2; ++i) calculate();
    std::vector<double> times, cpuTimes;
    MeshGL64 output;
    for (int i = 0; i < repetitions; ++i) {
      const auto cpuStart = ThreadTime();
      const auto start = Clock::now();
      output = calculate();
      const auto stop = Clock::now();
      const auto cpuStop = ThreadTime();
      times.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
      cpuTimes.push_back(double(cpuStop - cpuStart) / 1000);
    }
    const long unionExportPeak = PeakRSS();
    for (size_t i = 0; i < parts.size(); ++i) {
      const auto mesh = parts[i].GetMeshGL64();
      if (inputGeometry[i] != GeometryHash(mesh) || inputTangents[i] != TangentHash(mesh)) return 3;
    }
    std::sort(times.begin(), times.end());
    std::sort(cpuTimes.begin(), cpuTimes.end());
    if (!first) std::cout << ",\n";
    first = false;
    std::cout << "{\"name\":\"" << c.name << "\",\"input_triangles\":" << inputTriangles
              << ",\"inputs_have_tangents\":" << (inputsHaveTangents ? "true" : "false")
              << ",\"output_vertices\":" << output.NumVert()
              << ",\"output_triangles\":" << output.NumTri()
              << ",\"geometry_hash\":\"" << GeometryHash(output)
              << "\",\"tangent_hash\":\"" << TangentHash(output)
              << "\",\"tangent_scalars\":" << output.halfedgeTangent.size()
              << ",\"tangents_all_zero\":"
              << (std::all_of(output.halfedgeTangent.begin(), output.halfedgeTangent.end(),
                              [](double x) { return x == 0; }) ? "true" : "false")
              << ",\"input_peak_rss_kib\":" << inputPeak
              << ",\"union_export_peak_rss_kib\":" << unionExportPeak
              << ",\"median_us\":" << times[times.size()/2]
              << ",\"median_cpu_us\":" << cpuTimes[cpuTimes.size()/2]
              << ",\"samples_us\":[";
    for (size_t i = 0; i < times.size(); ++i) { if (i) std::cout << ','; std::cout << times[i]; }
    std::cout << "],\"samples_cpu_us\":[";
    for (size_t i = 0; i < cpuTimes.size(); ++i) { if (i) std::cout << ','; std::cout << cpuTimes[i]; }
    std::cout << "],\"input_geometry_hashes\":[";
    for (size_t i = 0; i < inputGeometry.size(); ++i) { if (i) std::cout << ','; std::cout << '"' << inputGeometry[i] << '"'; }
    std::cout << "],\"input_tangent_hashes\":[";
    for (size_t i = 0; i < inputTangents.size(); ++i) { if (i) std::cout << ','; std::cout << '"' << inputTangents[i] << '"'; }
    std::cout << "]}";
    std::cout.flush();
  }
  std::cout << "\n]\n";
  return 0;
}
