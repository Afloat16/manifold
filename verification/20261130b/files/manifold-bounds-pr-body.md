## Problem

A binary intersection of two nonempty CrossSections runs the complete Boolean2 arrangement even when the input bounds are well separated. Detailed 2D profiles used as clipping masks can spend tens of milliseconds constructing and classifying an arrangement whose result is already known to be empty.

## Change

Check the two polygon bounds before arranging an intersection. Reject only a strict separation greater than twice the operation epsilon, keeping touching and near-contact inputs on the existing arrangement path. Infer the epsilon inside Boolean2D so the intersection reuses those bounds instead of scanning the vertices again.

Union and difference retain their existing arrangement algorithms. There is no new API, persistent cache, or geometry approximation.

This is separate from #2056: that change stops later batch steps after an empty intermediate result; this change avoids the first arrangement for two nonempty, spatially separated operands.

## Validation

Base: `a945474eafae5e64c47d3a809d52be556985c607`.

- Final-source native CrossSection, CrossSectionComplex, offset corpus, triangulation and polygon suites: **301 passed**.
- Two added public-API controls also pass against the unchanged baseline; this is a performance improvement, not a claim of a baseline functional failure.
- Python binding suite: **146 passed, 1 skipped** (the free-threaded-Python-only case on regular CPython).
- Complete output polygon coordinates match baseline across all **20 benchmark cases**, in every process pair. Source polygons remain unchanged.
- Clang-format 20.1.8 on the changed lines and `git diff --check` pass.

Native test command:

```sh
build/test/manifold_test --gtest_filter='CrossSection*:*Triangulat*:*Polygon*'
```

Build: GCC 14.2, Linux x86-64, Release, `MANIFOLD_PAR=OFF`, C and Python bindings enabled. Python 3.12.14, nanobind 3.1.0, NumPy 2.5.5.

## Public-call benchmark

The probe calls the Python binding's `a ^ b` after constructing and materializing both operands. It compares the same native build configuration with the base or patched shared library, pinned to CPU 8. Each process uses two warmups and eleven measured calls; the table is the median of the per-process medians across five fresh baseline/candidate pairs, alternating their order. Both wall-clock and thread CPU times were recorded.

Selected wall-clock medians, in microseconds:

| Public workload | Base | Change |
| --- | ---: | ---: |
| 256-vertex radius-100 circles, x separation 250 | 240.642 | 1.629 |
| 4,096-vertex circles, x separation 250 | 4,784.128 | 12.156 |
| 16,384-vertex circles, x separation 250 | 21,531.463 | 45.155 |
| 6,144-vertex ring profiles, x separation 250 | 7,080.971 | 17.728 |
| Overlapping 256-vertex circles | 295.932 | 282.992 |
| A circle entirely inside a ring's hole (overlapping bounds) | 3,828.168 | 3,780.554 |
| Ordinary 256-vertex difference control | 293.158 | 306.246 |

Other cases cover separation along both axes, coincident and touching circles, square contacts and overlaps within and beyond the epsilon band, and union controls. The 16,384-vertex x-separated case is about 477 times faster in this setup; thread CPU medians independently change from 21,529.918 to 44.636 microseconds.

The benefit is specifically for intersections with separated bounds. It does not speed up arrangements whose bounds overlap. Small controls vary on the shared machine, including the roughly 4.5% slower difference control shown above; these measurements are not a claim of generally faster Boolean operations. The parallel backend and Wasm were not benchmarked.

