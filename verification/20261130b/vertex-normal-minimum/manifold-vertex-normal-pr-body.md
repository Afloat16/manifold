## Problem and change

`CalculateVertNormals` selects the minimum incident halfedge ID to keep the angle-weighted normal accumulation deterministic. The current loop starts every attempt at `INT_MAX`, so even edges that cannot improve the minimum execute a failing atomic read-modify-write.

Load the current minimum first and attempt a weak compare/exchange only while the candidate ID is smaller. Use relaxed accesses: each traversal joins before the next consumes the map, and the atomic value does not publish another payload. The selected edge and floating-point accumulation order stay unchanged.

## Validation

- Release sequential build: 358 relevant native tests passed; Python bindings 146 passed, 1 skipped.
- Release oneTBB build: 372 relevant native tests passed; Python bindings 146 passed, 1 skipped.
- Complete vertex positions, vertex/face normals, public mesh exports and downstream Boolean subtraction exports are byte-identical to the base in 12 states, each with eight repeated normal calculations, across sequential, TBB 1-thread and TBB 4-thread configurations. Shapes include spheres, a high-valence cone, cube, property-bearing mesh and disconnected components.
- `clang-format` and `git diff --check` passed. The final explanatory comment rebuild produced exactly the same two shared-library SHA-256 values as the tested builds.

## Public-path measurements

GCC 14.2, Linux, Release, debug/assertions disabled; oneTBB 2022.1 where enabled. Thirteen workloads per configuration, five fresh alternating process pairs, two warmups and eleven repetitions per process. Input generation, validation exports and hashing are outside timing. Wall time covers the complete public constructor plus `Status`, or nonlinear `WarpBatch` plus `Status`.

Representative medians (base -> change):

| Public operation | Sequential | TBB 4 threads |
| --- | ---: | ---: |
| Import 32,768-triangle sphere | 19.514 -> 18.329 ms | 11.390 -> 11.400 ms |
| Warp 32,768-triangle sphere | 11.863 -> 11.339 ms | 7.246 -> 6.845 ms |
| Warp 131,072-triangle sphere | 53.848 -> 51.083 ms | 27.003 -> 24.809 ms |

This is not a uniform speedup: the sequential 2,048-triangle warp is 2.17% slower, and the resolved-export negative control is 2.20% slower in the TBB 4-thread measurement. All 13 workloads and TBB 1-thread results are retained. Calling-thread CPU samples exclude worker CPU and are not presented as total parallel CPU cost. An initial TBB 4-thread group overlapped another process; it was excluded and repeated after that process stopped. Its text log/medians survive, but its per-process samples were overwritten; all final samples are retained.

Source: `126fd8a4278a9c9167a3710c23529df4cbabc378`, independently based on `a945474eafae5e64c47d3a809d52be556985c607`.
Reproduction scripts, full output checks, raw measurements and historical audit: https://github.com/Afloat16/manifold/tree/verification/core-improvements-20261130b/verification/20261130b/vertex-normal-minimum
