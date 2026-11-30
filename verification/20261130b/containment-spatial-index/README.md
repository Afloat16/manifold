# CrossSection containment spatial index: verification

Source commit: https://github.com/Afloat16/manifold/commit/b8251dc941ac261270fba3ccbbfc4532a3c43f20

Source tree: `701c229839d4f7c2e38296b3bb44e9af4561be97`.
Upstream base: `a945474eafae5e64c47d3a809d52be556985c607`.
Only `src/boolean2_offset.cpp` and `test/cross_section_complex_test.cpp` change in the source branch. This verification branch is a separate child and is not part of the proposed source diff.

## Change and invariants

For at least 256 retained rings with finite, nondegenerate bounds and no point shared by every expanded bounding box, build the existing Morton-ordered Collider over each parent's epsilon-expanded bounding box. Query each child's lower-left corner. Containing that corner is necessary for the unchanged `BoxInside` predicate; every surviving candidate still passes the original `BoxInside` and `RingInside` checks. Lowest original index wins equal-area ties regardless of traversal order. All rings, including positive ones, still take part in the parent search. Smaller, nonfinite, degenerate, and globally intersecting box collections keep the scan.

This adds O(n) temporary index storage. No memory reduction or unconditional worst-case complexity reduction is claimed. Existing Collider machinery is reused; the new work indexes 2D parent candidates.

## Correctness and test scope

Linux x86-64, GCC 14.2, Release, C++17, `MANIFOLD_PAR=OFF`, C and Python bindings enabled.

- 226 relevant native tests passed across CrossSection, CrossSectionComplex, CrossSectionOffsetCorpus and CBIND.
- The full Python bindings test directory: 146 passed, 1 skipped (free-threaded interpreter unavailable).
- Three new native cases cover 160 disjoint components with holes, epsilon-sensitive containment with over 256 rings, and equal-area parent ordering.
- Changed-range clang-format and git diff --check passed.
- 24 public `CrossSection.decompose()` geometries have exactly equal complete component order, polygon coordinates and per-component areas across all eight fresh-process runs; inputs remain unchanged. Equality checks use full data as well as saved hashes.

The native filter excludes `CBIND.meshgl_options_short_size_aborts`: Google Test's death-test stream capture attempts an unavailable `/tmp` file in this workspace. This is an environment limitation, not an all-suite pass. Windows, WASM, TBB, sanitizer and whole-project native suites were not run for this patch.

## Final benchmark

Public API timing includes the complete native decompose call and creation of the returned Python component list. Geometry creation, prior-result destruction, polygon snapshots and comparisons are outside timing. All shapes are generated geometries, not a captured application workload. Eight fresh sequential processes use ABBAABBA, one pinned CPU (3), two warmups and nine samples per case/process. The table reports the median of four process medians in **thread CPU milliseconds**; raw wall samples and all process ranges are preserved. Only the loaded shared library changes between baseline and candidate, and its actual path and SHA256 are checked from `/proc/self/maps`.

| Geometry | Baseline CPU ms | Candidate CPU ms | Ratio |
| --- | ---: | ---: | ---: |
| empty | 0.001165 | 0.001240 | 0.940x |
| single_circle | 0.001357 | 0.001224 | 1.109x |
| 4_disjoint_squares | 0.002256 | 0.002314 | 0.975x |
| 64_disjoint_squares | 0.030323 | 0.030268 | 1.002x |
| 512_disjoint_squares | 0.761938 | 0.292748 | 2.603x |
| 2048_disjoint_squares | 11.146458 | 1.309305 | 8.513x |
| 8192_disjoint_squares | 157.225898 | 5.338914 | 29.449x |
| 256_disjoint_circles | 0.281645 | 0.174958 | 1.610x |
| 256_circles_mirrored_translated | 0.282809 | 0.175776 | 1.609x |
| 512_clustered_squares_far_outlier | 0.749313 | 0.294233 | 2.547x |
| 256_nested_square_rings | 3.389164 | 3.275196 | 1.035x |
| one_outer_16_holes | 0.005435 | 0.005420 | 1.003x |
| one_outer_64_holes | 0.025499 | 0.025502 | 1.000x |
| one_outer_256_holes | 0.203520 | 0.127545 | 1.596x |
| one_outer_1024_holes | 2.678834 | 0.600128 | 4.464x |
| one_outer_4096_holes | 39.729124 | 2.546322 | 15.603x |
| 16_disjoint_annuli | 0.013109 | 0.012300 | 1.066x |
| 128_disjoint_annuli | 0.242567 | 0.127993 | 1.895x |
| 512_disjoint_annuli | 2.972438 | 0.620647 | 4.789x |
| nested_holes_islands | 1.073517 | 1.007207 | 1.066x |
| concave_outer_hole_island | 0.003617 | 0.003415 | 1.059x |
| tangent_hole_0 | 0.005920 | 0.005524 | 1.072x |
| tangent_hole_1e-10 | 0.005339 | 0.005093 | 1.048x |
| tangent_hole_1e-06 | 0.005353 | 0.005112 | 1.047x |

The empty-call control is approximately 6.4% slower at about 1.2 microseconds; four-square control is approximately 2.6% slower. These tiny timings do not establish general speedup. A previous prototype had an approximately 18.4% slowdown on 256 deeply nested rings. The final all-boxes-intersect fallback was added for that concrete case; the entire earlier eight-run set is retained separately. The final nested-ring median is slightly lower, with no claimed gain for this fallback.

No large-model, GPU, UI, or end-user application throughput claim is implied by this geometry benchmark.

## Reproduction

Build the base and source above separately in Release with the same compiler. Enable Python bindings and tests; use each build's `build/src` shared library and a freshly built binding module. The supplied benchmark itself needs the project's Python binding only:

```sh
PYTHONPATH=/path/to/build/bindings/python LD_LIBRARY_PATH=/path/to/base/build/src taskset -c 3 python benchmark_manifold_containment.py baseline.json A
PYTHONPATH=/path/to/build/bindings/python LD_LIBRARY_PATH=/path/to/candidate/build/src taskset -c 3 python benchmark_manifold_containment.py candidate.json B
```

Repeat sequentially in ABBAABBA order. `run_manifold_containment_bench.py` records the exact original workspace layout and full-data comparisons; adapt its directory constants and CPU affinity for another host. The saved configure/build logs record the full local build. `finish_manifold_containment_validation.py` records the final test/benchmark sequence.

Raw archive SHA256: `1ea650bacc9ff67621de8a4cb24ff29e1b5fd7db358c29b8ecc1af34b33460b7`; bytes: 177128.

## Novelty and capacity

136 fork refs were checked, including unpublished author branches: five offset-file variants and two complete containment-function variants. The only existing function difference was the separately proposed convex-parent predicate shortcut; neither variant indexed candidate parents. The author PR audit contains 83 all-state submissions. Relevant upstream history and discussions include #1749, #1751, #1755, #376, #1964, #2016 and #2085, plus targeted containment/index searches. No equivalent 2D candidate-index implementation or proposal was found in that checked material. General use of a BVH elsewhere is not claimed as novel. An earlier positive-parent-skip idea was excluded because the same invariant already appeared in #1964; that idea is absent from this patch.

At publication the base is unchanged and the author has 3 open upstream PRs. Eight new prepared Manifold source branches including this one reserve 11 of the user-specified 20 slots (one additional atomic-normal candidate is being validated). No stricter repository cap was found. PR creation has been rejected by the GitHub integration with HTTP 403; this source is not represented as an open or merged PR.
