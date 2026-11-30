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
#include "manifold/polygon.h"
#include <random>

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


struct Case { std::string name; Polygons points; bool section; };
SimplePolygon Circle(int n, double r = 100) {
  SimplePolygon p;
  for (int i = 0; i < n; ++i) {
    const double angle = 6.2831853071795864769 * i / n;
    p.push_back({r * std::cos(angle), r * std::sin(angle)});
  }
  return p;
}
int main(int argc, char** argv) {
  const int repetitions = argc > 1 ? std::stoi(argv[1]) : 11;
  std::vector<Case> cases;
  for (int n : {256, 8192, 65536}) {
    cases.push_back({"raw_circle_" + std::to_string(n), {Circle(n)}, false});
    cases.push_back({"section_circle_" + std::to_string(n), {Circle(n)}, true});
  }
  for (double radius : {1e-6, 1e6}) {
    cases.push_back({"scaled_raw_circle_" + std::to_string(radius), {Circle(8192, radius)}, false});
    cases.push_back({"scaled_section_circle_" + std::to_string(radius), {Circle(8192, radius)}, true});
  }
  auto outer = Circle(8192);
  auto inner = Circle(8192, 70);
  std::reverse(inner.begin(), inner.end());
  cases.push_back({"annulus_16384", {outer, inner}, true});
  std::mt19937 gen(20261130);
  std::uniform_real_distribution<double> dist(-100, 100);
  for (int n : {8192, 65536}) {
    SimplePolygon p;
    for (int i = 0; i < n; ++i) p.push_back({dist(gen), dist(gen)});
    cases.push_back({"cloud_" + std::to_string(n), {p}, false});
  }
  Polygons tiles;
  for (int x = 0; x < 10; ++x) for (int y = 0; y < 10; ++y) {
    auto p = Circle(128, 0.4);
    for (auto& v : p) { v.x += x; v.y += y; }
    tiles.push_back(std::move(p));
  }
  cases.push_back({"tile_grid_12800", tiles, true});
  cases.push_back({"square", {{{0, 0}, {10, 0}, {10, 10}, {0, 10}}}, true});
  cases.push_back({"empty", {}, false});
  std::cout << std::setprecision(17) << "[\n";
  bool first = true;
  for (const auto& c : cases) {
    const CrossSection section = c.section ? CrossSection(c.points) : CrossSection();
    const auto inputHash = Hash(c.points);
    const auto sectionHash = Hash(section.ToPolygons());
    const auto calculate = [&] { return c.section ? section.Hull() : CrossSection::Hull(c.points); };
    for (int i = 0; i < 2; ++i) calculate();
    std::vector<double> times, cpuTimes;
    CrossSection output;
    for (int i = 0; i < repetitions; ++i) {
      const auto cpuStart = ThreadTime();
      const auto start = Clock::now();
      output = calculate();
      const auto stop = Clock::now();
      const auto cpuStop = ThreadTime();
      cpuTimes.push_back(double(cpuStop - cpuStart) / 1000);
      times.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    if (inputHash != Hash(c.points) || sectionHash != Hash(section.ToPolygons())) return 3;
    if (!first) std::cout << ",\n";
    first = false;
    std::sort(times.begin(), times.end());
    std::sort(cpuTimes.begin(), cpuTimes.end());
    std::cout << "{\"name\":\"" << c.name << "\",\"input_hash\":\"" << inputHash
              << "\",\"section_input_hash\":\"" << sectionHash
              << "\",\"contours\":" << output.NumContour() << ",\"vertices\":" << output.NumVert()
              << ",\"area\":" << output.Area() << ",\"output_hash\":\"" << Hash(output.ToPolygons())
              << "\",\"median_us\":" << times[times.size()/2]
              << ",\"median_cpu_us\":" << cpuTimes[cpuTimes.size()/2]
              << ",\"sample_us\":[";
    for (size_t i = 0; i < times.size(); ++i) { if (i) std::cout << ','; std::cout << times[i]; }
    std::cout << "],\"sample_cpu_us\":[";
    for (size_t i = 0; i < cpuTimes.size(); ++i) { if (i) std::cout << ','; std::cout << cpuTimes[i]; }
    std::cout << "]}";
    std::cout.flush();
  }

  struct TriCase { std::string name; Polygons points; double tolerance; };
  std::vector<TriCase> triCases;
  for (int n : {256, 8192}) {
    auto a = Circle(n), b = Circle(n, 70);
    std::reverse(b.begin(), b.end());
    triCases.push_back({"triangulate_annulus_" + std::to_string(2 * n), {a, b}, 1e-6});
    auto star = Circle(n);
    for (int i = 1; i < n; i += 2) star[i] *= 0.8;
    triCases.push_back({"triangulate_star_" + std::to_string(n), {star}, 1e-6});
  }
  for (const auto& c : triCases) {
    const auto inputHash = Hash(c.points);
    for (int i = 0; i < 2; ++i) Triangulate(c.points, c.tolerance);
    std::vector<double> times, cpuTimes;
    std::vector<ivec3> output;
    for (int i = 0; i < repetitions; ++i) {
      const auto cpuStart = ThreadTime();
      const auto start = Clock::now();
      output = Triangulate(c.points, c.tolerance);
      const auto stop = Clock::now();
      const auto cpuStop = ThreadTime();
      cpuTimes.push_back(double(cpuStop - cpuStart) / 1000);
      times.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    uint64_t h = 1469598103934665603ULL;
    for (const auto& triangle : output) for (int index : {triangle.x, triangle.y, triangle.z})
      for (int b = 0; b < 4; ++b) { h ^= (uint32_t(index) >> (8 * b)) & 255; h *= 1099511628211ULL; }
    if (inputHash != Hash(c.points)) return 4;
    std::sort(times.begin(), times.end());
    std::sort(cpuTimes.begin(), cpuTimes.end());
    std::cout << ",\n{\"name\":\"" << c.name << "\",\"input_hash\":\"" << inputHash
              << "\",\"contours\":" << c.points.size()
              << ",\"triangles\":" << output.size() << ",\"output_triangle_hash\":\"" << h
              << "\",\"tolerance\":" << c.tolerance
              << ",\"median_us\":" << times[times.size()/2]
              << ",\"median_cpu_us\":" << cpuTimes[cpuTimes.size()/2] << ",\"sample_us\":[";
    for (size_t i = 0; i < times.size(); ++i) { if (i) std::cout << ','; std::cout << times[i]; }
    std::cout << "],\"sample_cpu_us\":[";
    for (size_t i = 0; i < cpuTimes.size(); ++i) { if (i) std::cout << ','; std::cout << cpuTimes[i]; }
    std::cout << "]}";
    std::cout.flush();
  }
  std::cout << "\n]\n";
}

