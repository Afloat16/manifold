# Faceted Compose refinement verification

Production source: [d91ea1cbbc1acc515a0adcc7f19615778f2cdba9](https://github.com/Afloat16/manifold/commit/d91ea1cbbc1acc515a0adcc7f19615778f2cdba9), based directly on upstream `a945474eafae5e64c47d3a809d52be556985c607`. The source tree is `fdd59009ddff22c9f2bc92606d08efbda4fe699a`, identical to the locally tested tree. This verification branch is separate from production.

## Findings

Compose previously creates a full zero-filled tangent array for entirely faceted inputs. Refine then selects weighted Bezier interpolation while properties remain linear. The public reproduction assigns position coordinates as properties and refines disjoint translated cubes by 3: the base y/z geometry/property error is 0.22222222222222224; the candidate error is zero. A single cube is correct in both. The fix leaves combined tangents absent unless some input supplies them, restoring linear refinement and avoiding invented tangent storage.

Explicitly supplied all-zero arrays are retained. Nine complete public controls for mixed, all-smooth, and explicit-zero arrays, before and after refinement, produce identical full mesh fields on the base and candidate. The mixed-input interpretation itself is unchanged.

The final production tree passed **360 native tests** and **146 Python binding tests with 1 skip**. The new linear-refinement regression fails on the base; the explicit-zero control passes on both. Final candidate library SHA-256 is `8cc8a27d6a9e75b6d86760a48cc2d68eeb615c25b2fab5de9ec5a9e958fd1d3e`.

## Measurements and limits

The timing run uses eleven public workloads, five alternating fresh base/candidate process pairs, CPU affinity 8, two warmups, and eleven repetitions. Timed work is fresh BatchBoolean(Add) evaluation plus full GetMeshGL64 export from resolved inputs. Complete mesh geometry/properties/topology/run metadata and unchanged input arrays match, except that the deliberately absent tangent output is empty for entirely faceted inputs.

Eight disjoint faceted spheres have 65,536 triangles. Exported tangent doubles change from 786,432 to zero. In separate fresh memory processes, one union/export with no warmup gives median peak RSS through input construction and export of 43,956 to 32,432 KiB (11,524 KiB or 26.2% lower). The smooth control is 15,348 to 15,344 KiB. Five fresh process pairs were used for each memory workload.

The large eight-sphere timing is 21,138.170 to 17,603.044 microseconds, but small faceted, mixed smooth/faceted, and overlapping controls are 4.4%, 7.1%, and 6.9% slower, respectively. This is a correctness/absent-tangent memory change, not a general Boolean performance claim. GCC 14.2 Release with MANIFOLD_PAR=OFF was used; parallel builds and other platforms were not measured.

## Contents

- `files/manifold-compose-new.json` records source/base/tree, author, tests, limitations, and prefilled PR details. PR creation through the connected integration returned 403; the branch is not a merged PR.
- `files/manifold-compose-summary-final.json` contains all individual process medians and final aggregates.
- `raw-results.tar.xz` contains 10 timing process JSON files, 20 fresh memory process JSON files, and the complete historical source/patch/search audit. Archive entries and readable files have SHA-256 and byte counts in `artifact-manifest.json`.
- The condensed audit retains all 83 authored PR links, 134 fork branches / 132 distinct heads, and the three exact historical Compose variants. Every inspected head allocates tangents unconditionally. Fourteen related upstream patch sets were distinguished from this fix.
- Baseline and candidate reproduction text, the nine-control JSON outputs, final test/build logs, and source verification metadata are readable separately.

## Reproduction

Build both source revisions with GCC 14.2, Release, and MANIFOLD_PAR=OFF. Put the candidate checkout/build at `manifold`, and the base library at `manifold-baseline/libmanifold.so.3`, beside the scripts. Compile the benchmark, then run its driver:

```sh
g++ -std=c++17 -O3 -I manifold/include -I manifold/build/include benchmark_manifold_compose.cpp -L manifold/build/src -lmanifold -o benchmark_manifold_compose
python run_manifold_compose.py
```

Compile `inspect_manifold_compose.cpp` and `check_manifold_compose.cpp` with the same include/link options. The latter includes the benchmark source for complete mesh hash helpers. Run each once with LD_LIBRARY_PATH set to each library directory and compare the emitted outputs. The inspection reproduction intentionally changes; all nine compatibility controls should match.

The final native selection, from inside the candidate checkout:

```sh
build/test/manifold_test --gtest_filter='Manifold.*:Smooth.*:Boolean.*:BooleanComplex.*:Context.*:Properties.*'
```

The benchmark driver records wall and thread CPU samples and validates result equality before writing its summary. Machine-dependent timings are not test thresholds.
