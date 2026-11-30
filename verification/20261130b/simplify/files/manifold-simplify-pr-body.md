## Problem

`CrossSection::Simplify()` allocates four bookkeeping arrays and a priority queue for each ring even when no vertex is removable at the effective tolerance. Detailed curves commonly retain all their vertices at the default tolerance, so this setup is discarded without performing a removal.

## Change

Scan the initial current-neighbor deviations before allocating simplifier state. Stop the scan at the first possible removal. If none exists, return the unchanged ring: without an initial removal, no neighboring deviation can change.

When any vertex may be removed, use the complete existing heap algorithm. Dynamic neighbor updates, deviation/index tie ordering, the three-vertex limit, small-contour filtering, and tolerance semantics remain unchanged. The returned contour still owns independent storage.

This is additional to #2009's removal of input copies and linear heap initialization. It avoids creating that state when there is no simplification work.

## Validation

Base: `a945474eafae5e64c47d3a809d52be556985c607`.

- **225 native tests passed**: the complete CrossSection, CrossSectionComplex, offset-corpus, and available C-binding cases, including existing collinear, curve-reduction, and exact-tie tests.
- **146 Python binding tests passed, 1 skipped** (the free-threaded-only test on ordinary CPython).
- Two new public-API tests preserve exact contour coordinates/order for annuli and disconnected islands, including reflected/rotated/translated input, and simplify a small hole while retaining its larger outer contour. Both verify unchanged inputs and pass against the unmodified baseline.
- All **22 public-call benchmark cases** have identical complete coordinate hashes, vertex/contour counts, areas, and unchanged inputs across all five fresh process pairs.
- The final library SHA-256 exactly matches the library used for the measurements.
- Clang-format 20.1.8 on changed lines and `git diff --check` pass.

The unrelated `CBIND.meshgl_options_short_size_aborts` test could not run: its Google Test stream capture uses a hardcoded `/tmp`, absent in this environment. The initial run stopped there; the final run excluded only that test:

```sh
build/test/manifold_test --gtest_filter='CrossSection*:CBIND.*-CBIND.meshgl_options_short_size_aborts'
```

## Public-call benchmark

Linux x86-64, GCC 14.2, Release, `MANIFOLD_PAR=OFF`, CPU affinity 8. Inputs are constructed and materialized before timing. Each fresh process performs two warmups and eleven measured calls. Values are medians of per-process medians over five baseline/candidate pairs, alternating their order; both wall and thread CPU time were recorded.

The largest retained-ring case is:

```cpp
auto section = CrossSection::Circle(100, {65536});
section.ToPolygons();  // materialize before timing
auto simplified = section.Simplify();
```

| Input / tolerance | Base (µs) | Change (µs) |
| --- | ---: | ---: |
| 256-point circle / default | 6.420 | 3.008 |
| 8192-point circle / default | 245.489 | 91.214 |
| 65536-point circle / default | 2700.517 | 807.343 |
| 8192-point-per-ring annulus / default | 553.925 | 182.858 |
| 8192-point alternating-radius contour / 0.001 | 223.411 | 91.266 |
| 8192-point circle / 0.001 | 2940.339 | 3035.076 |
| 8192-point circle / 1.0 | 3544.635 | 3332.562 |
| 65536-point circle / 0.000001 | 23487.900 | 22358.358 |
| 65536-point circle / 0.001 | 37292.804 | 36298.458 |
| 8192-point-per-ring annulus / 0.0001 | 4320.973 | 4402.300 |
| 8192-point-per-ring annulus / 0.01 | 6622.672 | 6486.389 |
| Collinear 4096-point rectangle / 0.0001 | 1078.327 | 1051.251 |
| Rounded offset profile / 0.001 | 3047.378 | 2979.073 |

The largest default-tolerance circle is **3.34 times faster**. Its ordinary C++ `new/new[]` requested bytes fall from **2,949,184 to 1,048,640** (64.4% less). These counters exclude direct malloc/aligned allocations and are not peak RSS.

Circles have radius 100. The annulus has radii 100/80 and 8192 vertices in each ring. The alternating-radius contour has radii 100±0.25. The offset profile starts with a centered 100×60 rectangle minus a radius-10, 4096-point circle, then offsets by 3 with round joins and 4096 circular segments.

The shortcut benefits rings with no eligible initial vertex. Actual-removal controls are included above: the 8192-point circle at 0.001 was about **3.2% slower**, and the annulus at 0.0001 about **1.9% slower**. Shared-host variation remains visible in the raw repetitions; the result is not a general speedup for decimation. The parallel backend and Wasm were not benchmarked.

