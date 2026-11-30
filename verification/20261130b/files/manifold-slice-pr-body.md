## Problem

`Manifold::Slice()` allocates a hash node for every intersected triangle, then looks up and erases each node while following the slice contours. Detailed circular walls and plates with many holes spend substantial time on this bookkeeping.

## Change

Collect the intersected face IDs contiguously and use visited bits when their ID range is dense enough. The bitmap is limited to at most one 64-bit word per hit, so a small slice does not initialize storage proportional to the entire mesh. Sparse ranges retain the existing hash-set walk.

Edge traversal, interpolation, ring orientation, and bottom-inclusive/top-exclusive slicing stay unchanged. The dense path can change contour order and the cyclic starting vertex of a contour; callers must not rely on those unspecified choices.

## Validation

Base: `a945474eafae5e64c47d3a809d52be556985c607`.

- 13 directly related native tests passed: all Slice tests, the extreme-radius cylinder slice, Bracelet/Gyroid slicing, both fillet workflows, and Boolean property extrusion.
- Complete Python binding suite: 146 passed, 1 skipped (the free-threaded-only test on ordinary CPython).
- Three new public-API tests cover a detailed extrusion with holes, an analytically checked tilted/refined cube, and sparse separated components with a large unsliced sphere. They check signed contour orientation, symmetric difference against expected sections, boundary heights, and unchanged complete source mesh payloads.
- The three added tests also pass against the unchanged baseline. This is a performance improvement, not a functional-failure claim.
- All 16 benchmark workloads preserve complete coordinate hashes, contour/vertex counts, and areas across five fresh process pairs, after canonicalizing contour order and cyclic starts without reversing any ring.
- Clang-format 20.1.8 on changed lines and `git diff --check` pass.

Native command:

```sh
build/test/manifold_test --gtest_filter='*Slice*:Manifold.CylinderExtremeRadiusRatio:Samples.Bracelet:Samples.GyroidModule:Smooth.Fillet*:Boolean.SimpleProperties'
```

## Public C++ benchmark

Linux x86-64, GCC 14.2, Release, `MANIFOLD_PAR=OFF`, CPU affinity 8. Each input is constructed and materialized before timing. Each fresh process performs two warmups and 21 measured `model.Slice(height)` calls. Values are medians of per-process medians over five baseline/candidate pairs, alternating execution order.

The cylinder case is:

```cpp
auto model = Manifold::Cylinder(20, 100, 100, {8192});
model.NumTri();  // materialize before timing
auto polygons = model.Slice(10);
```

The plate is an extrusion of a radius-60, 1024-vertex circle minus 25 radius-4, 128-vertex holes. Hole centers are `(15*x, 15*y)` for `x,y in {-2,-1,0,1,2}`; extrusion height is 10 and the interior slice height is 5.

| Workload | Base (µs) | Change (µs) |
| --- | ---: | ---: |
| 8-segment cylinder | 1.302 | 0.627 |
| 256-segment cylinder | 37.498 | 13.464 |
| 2048-segment cylinder | 286.592 | 101.211 |
| 8192-segment cylinder | 1236.366 | 487.300 |
| Same large cylinder rotated (12°, 5°, 17°) | 348.535 | 121.054 |
| Plate with 25 holes, interior | 642.271 | 216.810 |
| Same plate, bottom plane | 726.144 | 281.005 |
| Same plate, top plane (empty) | 162.104 | 167.221 |
| Radius-10 sphere, 256 segments, height 1.5 | 45.460 | 19.007 |
| Radius-10 sphere, 512 segments, height 1.5 | 104.220 | 98.868 |
| Sparse two-cube slice | 1.483 | 1.600 |
| Hollow sphere, height 1.5 | 51.696 | 21.332 |

The large cylinder is 2.54 times faster and the interior plate is 2.96 times faster in this setup. Ordinary C++ `new/new[]` calls during one warmed large-cylinder slice fall from 16,412 to 33; their requested bytes fall from 1,373,424 to 921,436. These counters exclude direct malloc/aligned allocation and do not measure peak RSS.

Sparse ranges still build the original hash set after collecting IDs. The two-cube control is about 7.9% slower (0.117 µs), and the empty top-plane control is about 3.2% slower; those regressions are included above. The sparse model contains 2×2×2 cubes at x=±10000 plus a radius-10, 256-segment sphere at z=100, and slices at z=0.5.

Results describe the public C++ Slice call. Python/C bindings additionally construct a CrossSection and were not benchmarked for speed. The parallel backend and Wasm were not benchmarked.
