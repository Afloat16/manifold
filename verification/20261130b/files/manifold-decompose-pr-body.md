## Problem

`CrossSection::Decompose()` tests every vertex of a candidate ring against every edge of a possible parent. A detailed circular plate with many curved holes therefore repeats the same containment work thousands of times. The public example below takes about 38 ms per decomposition on the baseline.

## Change

Use a sufficient containment test for strictly convex parent rings: if all four corners of the child's bounding box are strictly inside the parent, every child vertex is inside as well. Determine convexity lazily once per candidate parent, using normalized edge directions and the existing CCW predicate.

Boundary contacts, ambiguous turns, nonconvex parents, and boxes that do not fit continue through the complete vertex test. Four-vertex rings keep their existing test. The change preserves the input vertices, component ordering, and public API.

This is separate from #2016, which groups vertices and faces during 3D mesh decomposition. This patch changes the 2D ring containment work.

## Validation

Base: `a945474eafae5e64c47d3a809d52be556985c607`.

- Related native CrossSection, CrossSectionComplex, offset corpus, triangulation, and polygon suites: **300 passed** on the final source.
- Python binding suite: **146 passed, 1 skipped** (the free-threaded-Python-only test on regular CPython).
- The added public-API test covers nested holes and islands, a hole whose box extends outside its circular parent, a separate island within a concave parent's bounding box, and boundary contact. It includes rotation, reflection, translation, and small-scale inputs. It also passes on the unchanged baseline: this is a performance improvement, not a baseline functional-failure claim.
- **250** deterministic public-API geometry combinations produce identical complete-output coordinate hashes, component counts, and areas with the baseline. Input contours remain unchanged.
- All **16** benchmark workloads produce exactly the same complete output coordinates in all five process pairs.
- Clang-format 20.1.8 on changed lines and `git diff --check` pass.

Native test command:

```sh
build/test/manifold_test --gtest_filter='CrossSection*:*Triangulat*:*Polygon*'
```

Build: Linux x86-64, GCC 14.2, Release, `MANIFOLD_PAR=OFF`, C and Python bindings enabled. Python 3.12.14, nanobind 3.1.0, NumPy 2.5.5.

## Public-call benchmark

The measured operation is `section.decompose()` through the Python binding, after constructing and materializing each input. The main workload is:

```python
import manifold3d as m

hole = m.CrossSection.circle(25, 128)
holes = m.CrossSection.batch_boolean(
    [hole.translate((x, y))
     for x in (-400, -200, 0, 200, 400)
     for y in (-400, -200, 0, 200, 400)],
    m.OpType.Add,
)
section = m.CrossSection.circle(1000, 4096) - holes
section.to_polygons()
components = section.decompose()
```

The same build configuration uses either the baseline or patched native library. Processes are pinned to CPU 8. Each process performs two warmups and eleven measured calls. Values below are the median of the per-process medians across five fresh baseline/candidate process pairs, alternating their order. Both wall-clock and thread CPU time were recorded.

Wall-clock medians, in microseconds:

| Workload | Base | Change |
| --- | ---: | ---: |
| 256-vertex plate, 25 holes of 128 vertices | 2,502.299 | 98.529 |
| 1,024-vertex plate, same holes | 9,202.213 | 330.580 |
| 4,096-vertex plate, same holes | 38,172.570 | 1,226.548 |
| 4,096-vertex plate, one small 128-vertex hole | 1,512.499 | 113.815 |
| Ten nested circular contours | 2,432.940 | 691.238 |
| Close concentric ring requiring the complete test | 771.011 | 737.171 |
| Nonconvex star with nine holes | 206.368 | 212.884 |
| 25 disconnected circles | 28.118 | 28.809 |

The 4,096-vertex plate is about **31 times faster** in this setup. Other cases cover transformed and scaled plates, concave parents with separate islands, exact and near boundary contact, a single contour, and four-vertex holes.

The benefit depends on a multi-vertex child box fitting strictly inside a convex parent. The complete-test cases are not expected to improve; small controls vary on the shared machine, including the roughly 3% slower nonconvex-star control shown above. These numbers do not describe general Boolean or 3D decomposition performance. The parallel backend and Wasm were not benchmarked.
