## Problem and change

The 2D convex-hull scan calls `CCW(..., 0)` for every turn. The general tolerance calculation still squares the determinant and computes both squared edge lengths, although a zero tolerance only needs the determinant's sign.

Return that sign directly for positive or negative zero tolerance. Keep the existing length-dependent formula for every nonzero tolerance. The shared predicate remains the only orientation implementation used by the hull scan.

This also corrects a numerical edge case: a finite, nonzero determinant can survive while its square underflows to zero. For example, a square with side `1e-90` currently produces an empty raw-point hull; the new path retains its four corners. Exactly collinear finite points with overflowing squared edge lengths also return zero. This is an intentional correction to zero-tolerance behavior, so the change is not bit-for-bit equivalent at every floating-point scale. It does not make determinant evaluation exact or remove overflow/underflow in the determinant itself. Hull input containing NaN or infinity is still rejected before the scan.

## Validation

- 412 native tests passed, including all CrossSection, polygon/triangulation, Boolean and BooleanComplex tests, plus the new predicate test:
  `build/test/manifold_test --gtest_filter='CrossSection*:*Triangulat*:*Polygon*:Utils.CCWZeroTolerance:Boolean.*:BooleanComplex.*'`
- Python bindings: 146 passed, 1 skipped.
- The new public `HullRetainsSmallNonzeroTurns` regression fails against the base shared library and passes after this change.
- Regression coverage includes all four Hull entry points, unchanged input coordinates, scales from `1e-90` through `1e90`, signed zeros, repeated/collinear points, and the existing nonzero-tolerance classification.
- Formatting and `git diff --check` passed.

## Public API CPU measurements

GCC 14.2.0, Release, `MANIFOLD_PAR=OFF`, one process pinned to CPU 8. Five fresh baseline/candidate process pairs, alternating order; two warmups and eleven timed calls per case. Values below are medians of the five per-process medians. Inputs are constructed outside the timed region.

| Public call / input | Base | Change |
| --- | ---: | ---: |
| Raw-point Hull, 8192-point circle | 258.702 us | 201.819 us |
| Instance Hull, 8192-point circle | 246.404 us | 201.716 us |
| Instance Hull, 16384-point annulus | 630.368 us | 547.408 us |
| Instance Hull, grid of 100 circles / 12800 vertices | 517.731 us | 369.562 us |
| Raw-point Hull, 65536 random points | 10168.190 us | 10295.962 us |
| Triangulate, 512-point annulus, tolerance 1e-6 | 806.250 us | 825.602 us |
| Triangulate, 16384-point annulus, tolerance 1e-6 | 70966.894 us | 71090.274 us |

Across all 20 measured cases, hashes of every output coordinate in order (or every triangle index), output counts, hull areas, and unchanged inputs matched the base. The measurements include circles scaled to radii `1e-6` and `1e6`, point clouds, empty/square controls, and four nonzero-tolerance triangulation controls. The tiny-scale regression above is tested separately because its output intentionally changes.

The large point-cloud and small triangulation controls were about 1.3% and 2.4% slower respectively; this is not a general triangulation speedup. Parallel and WebAssembly performance were not measured.
