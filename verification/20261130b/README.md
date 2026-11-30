# Verification for three independent Manifold improvements

These files preserve the measurements and validation records for three independent source commits. This verification branch changes no production implementation and is not an additional proposed improvement.

| Improvement | Source commit | Base | Final tests |
| --- | --- | --- | --- |
| Separated CrossSection bounds | [e451b29123406d46ec93500b29de8a583afad4df](https://github.com/Afloat16/manifold/commit/e451b29123406d46ec93500b29de8a583afad4df) | a945474eafae5e64c47d3a809d52be556985c607 | 301 related native; 146 Python passed, 1 skipped |
| Convex containment in CrossSection decomposition | [b9883cc293f30311efe0e7eee25812adf3984004](https://github.com/Afloat16/manifold/commit/b9883cc293f30311efe0e7eee25812adf3984004) | same | 300 related native; 146 Python passed, 1 skipped |
| Dense triangle tracking during Slice | [cf295686b1e278d42e55ddfd83de1c6d6ff09b26](https://github.com/Afloat16/manifold/commit/cf295686b1e278d42e55ddfd83de1c6d6ff09b26) | same | 13 directly related native; 146 Python passed, 1 skipped |

The exact source trees are in [source-manifest.json](source-manifest.json). The three changes were tested independently against the common base, not stacked together.

## Contents

- [files/](files/) contains the original benchmark scripts, final summaries, final test logs, PR descriptions, source records, and deduplication evidence.
- [raw-results.tar.xz](raw-results.tar.xz) losslessly preserves all 30 final benchmark process outputs plus the two 250-case decomposition corpus outputs. Each benchmark has five fresh baseline/candidate process pairs. Complete polygon coordinates are preserved for bounds/decomposition; Slice records hashes of complete oriented cyclic coordinate sequences, counts, and area.
- [artifact-manifest.json](artifact-manifest.json) gives the archive SHA-256 and each original file's length and SHA-256. Packaging verified every archive member against its original bytes.
- [files/manifold-slice-branch-source-audit.json](files/manifold-slice-branch-source-audit.json) records the Slice function actually read at all 130 pre-existing fork branches / 128 distinct heads.

Unpack the original raw records with:

```sh
tar -xJf raw-results.tar.xz
```

## Reproduction notes

Native libraries and the Python extension were built with GCC 14.2, CMake 4.4.5, Release, and `MANIFOLD_PAR=OFF`, with C/Python bindings enabled. The Python binding used Python 3.12.14, nanobind 3.1.0 and NumPy 2.5.5. Clang-format 20.1.8 was applied only to changed lines. Assertions/strict/debug options were off for the matched timing builds.

Build a separate checkout at the base and at each exact source commit. Run the corresponding script once per fresh process with the correct `LD_LIBRARY_PATH` and `PYTHONPATH` for that checkout. The two Python benchmarks take their JSON destination as their sole argument. Both pin CPU 8 internally, run two warmups, and time eleven calls. The corpus checker takes a JSON destination. Original paths in the records identify the build used; relocate paths when reproducing.

For Slice, compile `files/benchmark_manifold_slice.cpp` with C++17/O3 against the built Manifold headers/library, then select the base or candidate library with `LD_LIBRARY_PATH` and run `taskset -c 8 ./benchmark_manifold_slice 21`. It performs two warmups. The archived runner documents the alternating five-pair sequence and comparison rules.

Exact native test commands and workload definitions are preserved in each `*-pr-body.md`. Source changes and new native tests are in their source commits. The archived logs are from those final tested trees. An earlier 825-test full run was on an intermediate bounds tree and is deliberately not presented as final-tree evidence.

## Interpretation limits

- Bounds: the large speedup applies to strictly separated finite bounding boxes. It is not a general Boolean speedup; an ordinary-difference control was about 4.5% slower.
- Decomposition: the shortcut requires a child box strictly within a convex parent. The full containment path remains for concavity/boundary cases; one nonconvex-star control was about 3% slower.
- Slice: contour order and cyclic start vertices can change, but canonicalization never reverses a ring. The sparse two-cube control was 7.9% slower (0.117 microseconds); the top-plane empty slice was 3.2% slower. C++ new/new[] request counts are not peak RSS. Python/C CrossSection construction, parallel-backend speed, and Wasm speed were not measured.

Source branches exist. PR creation returned GitHub integration 403; the source records preserve complete prefilled links and do not claim an opened or merged PR.

