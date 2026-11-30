#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <iomanip>
#include <iostream>
#include <new>
#include <numeric>
#include <string>
#include <vector>
#include "manifold/manifold.h"
#include "manifold/cross_section.h"

static bool countAllocations = false;
static size_t allocatedBytes = 0;
static size_t allocationCount = 0;
void* operator new(size_t n) {
  if (countAllocations) { allocatedBytes += n; ++allocationCount; }
  if (void* p = std::malloc(n ? n : 1)) return p;
  throw std::bad_alloc();
}
void* operator new[](size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete[](void* p, size_t) noexcept { std::free(p); }

using namespace manifold;
using Clock = std::chrono::steady_clock;
uint64_t ThreadTime() {
  timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return uint64_t(t.tv_sec) * 1000000000ULL + t.tv_nsec;
}
bool Less(const vec2& a, const vec2& b) {
  return a.x < b.x || (a.x == b.x && a.y < b.y);
}
Polygons Canonical(Polygons polys) {
  for (auto& poly : polys) {
    if (poly.empty()) continue;
    size_t best = 0;
    for (size_t i = 1; i < poly.size(); ++i) {
      for (size_t j = 0; j < poly.size(); ++j) {
        const auto& a = poly[(i + j) % poly.size()];
        const auto& b = poly[(best + j) % poly.size()];
        if (Less(a, b)) { best = i; break; }
        if (Less(b, a)) break;
      }
    }
    std::rotate(poly.begin(), poly.begin() + best, poly.end());
  }
  std::sort(polys.begin(), polys.end(), [](const auto& a, const auto& b) {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), Less);
  });
  return polys;
}
uint64_t Hash(const Polygons& polys) {
  uint64_t h = 1469598103934665603ULL;
  auto add = [&](uint64_t x) { for (int i = 0; i < 8; ++i) { h ^= x & 255; h *= 1099511628211ULL; x >>= 8; } };
  add(polys.size());
  for (const auto& poly : polys) {
    add(poly.size());
    for (const auto& p : poly) {
      uint64_t x, y;
      std::memcpy(&x, &p.x, 8); std::memcpy(&y, &p.y, 8);
      add(x); add(y);
    }
  }
  return h;
}

struct Case { std::string name; std::function<CrossSection()> build; double tolerance; };
CrossSection Ripple(int n) {
  SimplePolygon ring;
  for (int i = 0; i < n; ++i) {
    const double a = 2 * 3.14159265358979323846 * i / n;
    const double r = 100 + (i % 2 == 0 ? 0.25 : -0.25);
    ring.push_back({r * std::cos(a), r * std::sin(a)});
  }
  return CrossSection(ring);
}
CrossSection SubdividedRectangle(int n) {
  SimplePolygon ring;
  for (int i = 0; i < n; ++i) ring.push_back({100.0 * i / n, 0});
  for (int i = 0; i < n; ++i) ring.push_back({100, 100.0 * i / n});
  for (int i = 0; i < n; ++i) ring.push_back({100.0 - 100.0 * i / n, 100});
  for (int i = 0; i < n; ++i) ring.push_back({0, 100.0 - 100.0 * i / n});
  return CrossSection(ring);
}
int main(int argc, char** argv) {
  const int repetitions = argc > 1 ? std::stoi(argv[1]) : 7;
  std::vector<Case> cases;
  for (int n : {256, 8192, 65536})
    for (double t : {0.0, 1e-6, 0.001, 1.0})
      cases.push_back({"circle_" + std::to_string(n) + "_" + std::to_string(t), [n] { return CrossSection::Circle(100, {n}); }, t});
  for (double t : {0.0, 0.0001, 0.01})
    cases.push_back({"annulus_8192_" + std::to_string(t), [] { return CrossSection::Circle(100, {8192}) - CrossSection::Circle(80, {8192}); }, t});
  for (double t : {0.0, 0.001, 0.3})
    cases.push_back({"ripple_8192_" + std::to_string(t), [] { return Ripple(8192); }, t});
  cases.push_back({"rectangle_4096", [] { return SubdividedRectangle(1024); }, 1e-4});
  cases.push_back({"offset_profile", [] {
    return (CrossSection::Square({100, 60}, true) - CrossSection::Circle(10, {4096}))
        .Offset(3, CrossSection::JoinType::Round, 2, {4096});
  }, 0.001});
  cases.push_back({"empty", [] { return CrossSection(); }, 0});
  cases.push_back({"square", [] { return CrossSection::Square({10, 10}); }, 0});
  std::cout << std::setprecision(17) << "[\n";
  bool first = true;
  for (const auto& c : cases) {
    const CrossSection input = c.build();
    const auto inputHash = Hash(input.ToPolygons());
    const size_t numVert = input.NumVert();
    for (int i = 0; i < 2; ++i) input.Simplify(c.tolerance);
    std::vector<double> times, cpuTimes;
    CrossSection output;
    for (int i = 0; i < repetitions; ++i) {
      const auto cpuStart = ThreadTime();
      const auto start = Clock::now();
      output = input.Simplify(c.tolerance);
      const auto stop = Clock::now();
      const auto cpuStop = ThreadTime();
      cpuTimes.push_back(double(cpuStop - cpuStart) / 1000);
      times.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    allocatedBytes = 0; allocationCount = 0; countAllocations = true;
    output = input.Simplify(c.tolerance);
    countAllocations = false;
    const auto bytes = allocatedBytes, allocations = allocationCount;
    const auto outputHash = Hash(output.ToPolygons());
    if (inputHash != Hash(input.ToPolygons())) return 3;
    if (!first) std::cout << ",\n";
    first = false;
    std::sort(times.begin(), times.end());
    std::sort(cpuTimes.begin(), cpuTimes.end());
    std::cout << "{\"name\":\"" << c.name << "\",\"tolerance\":" << c.tolerance
              << ",\"input_vertices\":" << numVert << ",\"input_hash\":\"" << inputHash
              << "\",\"contours\":" << output.NumContour() << ",\"vertices\":" << output.NumVert()
              << ",\"area\":" << output.Area() << ",\"output_hash\":\"" << outputHash
              << "\",\"median_us\":" << times[times.size()/2]
              << ",\"median_cpu_us\":" << cpuTimes[cpuTimes.size()/2]
              << ",\"new_calls\":" << allocations << ",\"requested_new_bytes\":" << bytes
              << ",\"sample_us\":[";
    for (size_t i = 0; i < times.size(); ++i) {
      if (i) std::cout << ',';
      std::cout << times[i];
    }
    std::cout << "],\"sample_cpu_us\":[";
    for (size_t i = 0; i < cpuTimes.size(); ++i) {
      if (i) std::cout << ',';
      std::cout << cpuTimes[i];
    }
    std::cout << "]}";
    std::cout.flush();
  }
  std::cout << "\n]\n";
}
