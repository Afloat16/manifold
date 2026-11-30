# Shared-property import verification

Production source: [`57864adcd89e899a234ea0cc2d4f9664d4522cb4`](https://github.com/Afloat16/manifold/commit/57864adcd89e899a234ea0cc2d4f9664d4522cb4).
Base: `a945474eafae5e64c47d3a809d52be556985c607`.
Tested local source: `d670459aa84ca408c074948641d6a039b9a5ac0f`; its tree and the published source tree are both `872d3b766683c214735d30bd9bde8583929f8864`.
This evidence branch is separate from the production branch and is not another improvement.

## What was verified

The existing HasSimpleProps predicate proves that every eligible same-mesh duplicate-property union is an identity. The production patch returns before constructing the graph in that case. The subsequent compaction and constructor phase boundaries remain intact. Discontinuous indices and cross-run cases use the old path when the conservative predicate fails.

358 relevant native tests passed; 146 Python binding tests passed and one skipped. The selected native suites, raw complete logs and measured shared-library SHA-256 are in the record. No full-repository, parallel-build, assertion-build or other-platform test claim is made.

All 17 final workloads compare complete serialized exported arrays and metadata byte-for-byte. The allocation verifier records each binary length and SHA-256, then deletes the reproducible temporary binary exports. Source MeshGL32/64 arrays are checked unchanged. The sphere, cube, duplicate triangle-soup, multi-run, unused-property and early/late seam cases all use the public constructor.

The main result is 1,048,608 fewer cumulative allocation-request bytes per 32,768-triangle shared-property import: 20,017,436 -> 18,968,828, 62 -> 58 malloc/calloc/realloc calls. The glibc-specific allocation build counts C++ new through malloc as well as Manifold's Vec allocations; it does not measure peak memory or live allocation size. Timing is from a separate binary without malloc interposition. The normal C++ new counter in that binary is only a subset and is not the headline total.

Five fresh alternating pairs, two warmups and eleven repetitions, pinned to CPU 8. Timing improvements are small and variable; the 8,192-triangle shared-normal and last-triangle seam cases regress by 4.5% and 3.2%. The archive includes the initial fifteen-case pilot/first five pairs, followed by the final seventeen-case run with first/last seam controls added. All phases use the same production patch; only the final seventeen-case results are summarized in the PR.

## Reproduction

Use the production/base checkout's normal CMake configuration with GCC 14.2, Release `-O3 -DNDEBUG`, MANIFOLD_PAR=OFF, MANIFOLD_DEBUG=OFF, MANIFOLD_ASSERT=OFF, MANIFOLD_TEST=ON, MANIFOLD_PYBIND=ON and MANIFOLD_CBIND=ON. The Python binding run used Python 3.12 and the repository's binding test requirements. This is the tested layout; paths can be adjusted in the scripts:

```
manifold/                 candidate source and build/
manifold-baseline/        base libmanifold.so.3
benchmark_manifold_import.cpp
run_manifold_import.py
verify_manifold_import_allocations.py
```

Compile the timing executable:

```sh
c++ -O3 -DNDEBUG -std=c++17 benchmark_manifold_import.cpp -I manifold/include -I manifold/build/include -L manifold/build/src -lmanifold -Wl,-rpath,$PWD/manifold/build/src -o benchmark_manifold_import
python run_manifold_import.py
```

Compile the separate glibc allocation executable:

```sh
c++ -O3 -DNDEBUG -DTRACK_MALLOC -std=c++17 benchmark_manifold_import.cpp -I manifold/include -I manifold/build/include -L manifold/build/src -lmanifold -Wl,-rpath,$PWD/manifold/build/src -o benchmark_manifold_import_alloc
python verify_manifold_import_allocations.py
```

Relevant native tests and Python tests from the candidate checkout:

```sh
build/test/manifold_test --gtest_filter='Manifold.*:Smooth.*:Boolean.*:BooleanComplex.*:Context.*:Properties.*'
PYTHONPATH=build/bindings/python python -m pytest bindings/python/tests -q
clang-format --dry-run --Werror src/impl.cpp
git diff a945474eafae5e64c47d3a809d52be556985c607 --check
```

## Historical audit

83 author PRs (including closed/unmerged), 135 fork branches / 133 distinct heads, all current DedupePropVerts definitions and constructor call regions, 17 relevant upstream PR diffs and related discussion/search records were checked. The fork function has one identical version; all seven constructor-region variants call it unconditionally. #1092's old per-edge self-pair check still allocated and traversed the full graph. It is distinct from this whole-pass precheck and was not restored. Raw records are in the archive.

Archive SHA-256: `c3c28a14e6dc8f8906deb18a66ead098c3a7dc1e0d7cb2f23b03f6c96c35945e`.
