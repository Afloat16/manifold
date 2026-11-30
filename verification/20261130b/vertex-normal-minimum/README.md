# Vertex-normal minimum verification

Production source: [`126fd8a4278a9c9167a3710c23529df4cbabc378`](https://github.com/Afloat16/manifold/commit/126fd8a4278a9c9167a3710c23529df4cbabc378).
Base: `a945474eafae5e64c47d3a809d52be556985c607`.
Local tested commit: `831664cd49c1742c7f42394ba212712d28e630e3`.
Both production trees: `c9f1ffdf0ac31a926de6333daa2e1b8b9d7fd22c`.
This verification directory is independent of the production branch and is not another improvement.

## Correctness and scope

The minimum incident halfedge ID determines the accumulation start for angle-weighted vertex normals. A load can avoid a failing atomic read-modify-write when a candidate cannot improve the minimum. The value only decreases; weak compare/exchange updates the observed value on failure and retries only if still useful. The initialization, minimum selection and accumulation passes join in that order. No payload is published through the integer map, so relaxed accesses suffice. The minimum edge, vertex traversal and floating-point accumulation order remain unchanged.

Sequential Release: 358 native tests; parallel Release: 372 native tests. Native filter: `Manifold.*:Smooth.*:Boolean.*:BooleanComplex.*:Context.*:Properties.*`. Both Python binding runs: 146 passed / 1 skipped. All complete logs are included. These are relevant-suite results, not an assertion of a complete repository gate. GCC14.2 Linux, Python3.12, `MANIFOLD_DEBUG=OFF`, `MANIFOLD_ASSERT=OFF`.

The separate exact-state diagnostic calls the real production internal constructor and WarpBatch to serialize all positions, vertex normals and face normals. It requires eight repeated calculations to match, then wraps the valid result with the public FromImpl API and performs an actual Boolean subtraction. The complete public outputs before and after subtraction are appended. Twelve states cover import and nonlinear warp of small/large spheres, a high-valence cone, cube, a mesh with normal properties and disconnected components. Every byte matches baseline/candidate and sequential/TBB1/TBB4; byte lengths and SHA-256 values are retained, temporary binary dumps removed. The diagnostic does not reimplement the normal formula.

The final two-line source comment was added after the measurements. Both configurations were rebuilt, and both library SHA-256 values exactly match those used for all verification. The final source and remote metadata are recorded. Successful builds emitted existing missing-/tmp jobserver warnings during binding-stub generation; they are retained, not suppressed.

## Public-path performance

The timing harness calls the public MeshGL64 constructor plus Status, nonlinear WarpBatch plus Status, and resolved GetMeshGL64 as a negative control. Input generation and output export/hash validation occur outside timing. It checks complete exported mesh/metadata hashes and verifies input geometry remains unchanged. The allocation interposition helpers are disabled throughout this harness; no memory reduction is claimed.

Each of three configurations has thirteen workloads, five fresh alternating process pairs, two warmups and eleven repetitions. Sequential and TBB1 use CPU4; final TBB4 uses CPU4-7 and explicit oneTBB global_control=4. The exact-state TBB4 diagnostic used CPU2-5. Primary measure is wall time. Calling-thread CPU samples omit worker CPU and must not be interpreted as total parallel CPU consumption.

Representative complete WarpBatch medians: 131072-triangle sphere TBB4 27.002950 -> 24.808829ms (-8.13%), sequential 53.848149 -> 51.083096ms (-5.13%). The 32768-triangle warp is 7.245751 -> 6.845486ms with TBB4. This is not a uniform speedup: sequential small-sphere warp +2.17%, TBB4 resolved-export control +2.20%, TBB4 32768-triangle import +0.09%. Full results including one-thread parallel are in the three summary files; each final raw process output is in the archive.

The first TBB4 group overlapped a separately reported CPU7 process. It was excluded and repeated after that process exited. The old text log and its printed medians remain; an incorrect relative-path archival command meant its per-process samples were overwritten. This retention limitation is documented in the included contention note. All final official thirty process outputs are retained. Initial sequential/pilot outputs remain exploratory and are not substituted for final controls.

## Reproduction

Build the base and candidate normally with CMake Release and the above flags, once with `MANIFOLD_PAR=OFF`, once `ON`, tests and Python/C bindings enabled. The environment's existing oneTBB runtime 2022.1.0 was paired with official v2022.1.0 headers, commit `45587e94dfb6dfe00220c5f520020a5bc745e92f`, via a local imported CMake target. No TBB source code was modified. Adjust the checked-in scripts' relative paths/affinities for a reproduction host.

Expected library layout:

```
manifold/                         candidate checkout: build/, build-tbb/
manifold-baseline/libmanifold.so.3  base sequential library
manifold-vertex-normal-seq/libmanifold.so.3  candidate sequential library
manifold-vertex-normal-tbb-base/libmanifold.so.3  base parallel library
onetbb-headers/include/            official v2022.1.0 headers
```

Compile the public timing harness (use the host's equivalent TBB library path if different):

```sh
c++ -O3 -DNDEBUG -std=c++17 benchmark_manifold_vertex_normals.cpp -I manifold/include -I manifold/build/include -L manifold/build/src -lmanifold -Wl,-rpath,$PWD/manifold/build/src -o benchmark_manifold_vertex_normals_seq
c++ -O3 -DNDEBUG -std=c++17 -DUSE_TBB benchmark_manifold_vertex_normals.cpp -I manifold/include -I manifold/build-tbb/include -I onetbb-headers/include -L manifold/build-tbb/src -lmanifold /lib/x86_64-linux-gnu/libtbb.so.12 -Wl,-rpath,$PWD/manifold/build-tbb/src -o benchmark_manifold_vertex_normals_tbb
python run_manifold_vertex_normals.py
```

Compile the exact-state diagnostic with the matching actual `MANIFOLD_PAR` macro: **-1**, not zero, for the sequential build; 1 for the parallel build.

```sh
c++ -O3 -DNDEBUG -std=c++17 -DMANIFOLD_PAR=-1 verify_manifold_vertex_normals.cpp -I manifold/src -I manifold/include -I manifold/build/include -L manifold/build/src -lmanifold -Wl,-rpath,$PWD/manifold/build/src -o verify_manifold_vertex_normals_seq
c++ -O3 -DNDEBUG -std=c++17 -DMANIFOLD_PAR=1 -DUSE_TBB verify_manifold_vertex_normals.cpp -I manifold/src -I manifold/include -I manifold/build-tbb/include -I onetbb-headers/include -L manifold/build-tbb/src -lmanifold /lib/x86_64-linux-gnu/libtbb.so.12 -Wl,-rpath,$PWD/manifold/build-tbb/src -o verify_manifold_vertex_normals_tbb
python run_verify_manifold_vertex_normals.py
```

Native/Python gates from the candidate checkout (repeat with build-tbb):

```sh
build/test/manifold_test --gtest_filter='Manifold.*:Smooth.*:Boolean.*:BooleanComplex.*:Context.*:Properties.*'
PYTHONPATH=build/bindings/python python -m pytest bindings/python/tests -q
clang-format --dry-run --Werror src/impl.cpp
git diff a945474eafae5e64c47d3a809d52be556985c607 --check
```

## Historical audit

83 author PRs including closed/unmerged, 136 fork branches / 134 distinct heads, and fourteen relevant upstream full PR diffs plus discussion were inspected. Every fork CalculateVertNormals is the same old unconditional-first-CAS function. #1445 establishes minimum-edge determinism and remains respected. #1190/#1791 load/weak-CAS AtomicAdd implementations perform a different operation; no proposal to avoid non-improving minimum RMWs was found. Raw branch/function records, search responses, PR patches and comments are retained in the archive.

Archive SHA-256: `7b328729dd22064ac7d111925eef6cb5c0dd51291f1e0d4db3cd684d85046008`.
