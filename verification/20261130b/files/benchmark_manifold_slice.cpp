#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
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
struct Case { std::string name; std::function<Manifold()> build; double height; };
Manifold Plate() {
  std::vector<CrossSection> holes;
  for (int x = -2; x <= 2; ++x) for (int y = -2; y <= 2; ++y)
    holes.push_back(CrossSection::Circle(4, {128}).Translate({15.0 * x, 15.0 * y}));
  const auto section = CrossSection::Circle(60, {1024}) - CrossSection::BatchBoolean(holes, OpType::Add);
  return Manifold::Extrude(section.ToPolygons(), 10);
}
int main(int argc, char** argv) {
  const int repetitions = argc > 1 ? std::stoi(argv[1]) : 7;
  std::vector<Case> cases;
  for (int n : {8, 256, 2048, 8192})
    cases.push_back({"cylinder_" + std::to_string(n), [n] { return Manifold::Cylinder(20, 100, 100, {n}); }, 10});
  cases.push_back({"tilted_cylinder", [] { return Manifold::Cylinder(20, 100, 100, {8192}).Rotate(12, 5, 17); }, 10});
  cases.push_back({"plate_25_holes", Plate, 5});
  cases.push_back({"plate_bottom", Plate, 0});
  cases.push_back({"plate_top", Plate, 10});
  for (int n : {64, 128, 256, 512})
    cases.push_back({"sphere_" + std::to_string(n), [n] { return Manifold::Sphere(10, {n}); }, 1.5});
  cases.push_back({"sparse_two_cubes", [] {
    return Manifold::BatchBoolean({Manifold::Cube({2, 2, 2}).Translate({-10000, 0, 0}),
                                  Manifold::Sphere(10, {256}).Translate({0, 0, 100}),
                                  Manifold::Cube({2, 2, 2}).Translate({10000, 0, 0})}, OpType::Add);
  }, 0.5});
  cases.push_back({"hollow_sphere", [] { return Manifold::Sphere(10, {128}) - Manifold::Sphere(8, {128}); }, 1.5});
  cases.push_back({"empty", [] { return Manifold(); }, 0});
  cases.push_back({"outside", [] { return Manifold::Cylinder(20, 100, 100, {8192}); }, 21});
  std::cout << std::setprecision(17) << "[\n";
  bool first = true;
  for (const auto& c : cases) {
    Manifold model = c.build();
    const size_t numTri = model.NumTri();
    if (model.Status() != Manifold::Error::NoError) return 2;
    const auto bounds = model.BoundingBox();
    const double volume = model.Volume();
    for (int i = 0; i < 2; ++i) model.Slice(c.height);
    std::vector<double> times;
    Polygons output;
    for (int i = 0; i < repetitions; ++i) {
      const auto start = Clock::now();
      output = model.Slice(c.height);
      const auto stop = Clock::now();
      times.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    allocatedBytes = 0; allocationCount = 0; countAllocations = true;
    output = model.Slice(c.height);
    countAllocations = false;
    const auto bytes = allocatedBytes, allocations = allocationCount;
    const auto rawHash = Hash(output);
    const auto canonical = Canonical(output);
    const size_t vertices = std::accumulate(output.begin(), output.end(), size_t{0}, [](size_t n, const auto& p) { return n + p.size(); });
    const double area = CrossSection(output).Area();
    if (numTri != model.NumTri() || bounds != model.BoundingBox() || volume != model.Volume()) return 3;
    if (!first) std::cout << ",\n";
    first = false;
    std::sort(times.begin(), times.end());
    std::cout << "{\"name\":\"" << c.name << "\",\"triangles\":" << numTri
              << ",\"contours\":" << output.size() << ",\"vertices\":" << vertices
              << ",\"area\":" << area << ",\"canonical_hash\":\"" << Hash(canonical)
              << "\",\"raw_hash\":\"" << rawHash << "\",\"median_us\":" << times[times.size()/2]
              << ",\"new_calls\":" << allocations << ",\"requested_new_bytes\":" << bytes
              << ",\"sample_us\":[";
    for (size_t i = 0; i < times.size(); ++i) {
      if (i) std::cout << ',';
      std::cout << times[i];
    }
    std::cout << "]}";
    std::cout.flush();
  }
  std::cout << "\n]\n";
}
