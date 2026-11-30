# Simplify: rings with no removable vertex

Verification for independent source commit [786a097f183bd3a67e78256cfb4156b0816614af](https://github.com/Afloat16/manifold/commit/786a097f183bd3a67e78256cfb4156b0816614af), based on `a945474eafae5e64c47d3a809d52be556985c607`. Exact source tree: `906594b806bfd19985ca1b3f8bf69064d472e0c4`.

This evidence folder contains no production change and does not represent an additional improvement. The source is independent of the other three Manifold patches linked from the parent directory.

## Final results

- 225 related native tests passed, including all CrossSection suites and all available C-binding cases.
- One unrelated C ABI death test could not run because Google Test uses a hardcoded absent `/tmp` directory. The initial aborted log is preserved alongside the final run, which excluded only `CBIND.meshgl_options_short_size_aborts`.
- Complete Python binding suite: 146 passed, 1 skipped.
- Both new geometry tests also passed against the unchanged baseline.
- All 22 benchmark workloads preserved full coordinate hashes including contour/vertex order, counts, areas, and source input hashes in every fresh process pair.
- The final built library and the benchmarked candidate library have the same SHA-256: `27e79eeeefe0156ca8b4ae6af260688b9ec4d2ec4f86146d26b88bf33d98ed1e`.

Default-tolerance wall medians were 2700.517 → 807.343 microseconds for a 65536-point radius-100 circle, and 553.925 → 182.858 microseconds for an annulus with 8192 points in each ring. Ordinary C++ new/new[] requested bytes for the large circle fell from 2,949,184 to 1,048,640. This is not peak RSS.

Actual-removal controls are preserved too: an 8192-point circle at tolerance 0.001 was 3.2% slower, and the annulus at 0.0001 was 1.9% slower. Other removal/offset cases varied around their original times. See the complete table and scope in [files/manifold-simplify-pr-body.md](files/manifold-simplify-pr-body.md).

## Files and reproduction

[raw-results.tar.xz](raw-results.tar.xz) contains all ten final baseline/candidate process records, not reduced summaries. [artifact-manifest.json](artifact-manifest.json) records original file sizes and SHA-256 values; all archived members were verified against the original bytes. Unpack with `tar -xJf raw-results.tar.xz`.

Compile [files/benchmark_manifold_simplify.cpp](files/benchmark_manifold_simplify.cpp) with C++17/O3 against a matching Manifold build, then run:

```sh
LD_LIBRARY_PATH=/path/to/base-or-candidate/build/src taskset -c 8 ./benchmark_manifold_simplify 11
```

Inputs are constructed and materialized before timing. The script performs two warmups and records eleven wall/thread-CPU measurements per case. Five independent baseline/candidate process pairs were alternated. [files/run_manifold_simplify.py](files/run_manifold_simplify.py) preserves the comparison logic and original layout; adjust its workspace paths when reproducing.

Build: GCC 14.2, Release, MANIFOLD_PAR=OFF; Python 3.12.14, nanobind 3.1.0, NumPy 2.5.5. Changed lines pass clang-format 20.1.8 and git diff --check.

[files/manifold-simplify-dedup.json](files/manifold-simplify-dedup.json) includes the actual SimplifyRing code from all 132 previous fork branches / 130 distinct heads, plus relevant prior PR changes and discussions. No prior no-removal precheck was found.

PR creation returned integration 403. The complete prefilled link is preserved in the source record; this evidence does not claim an opened or merged PR.

