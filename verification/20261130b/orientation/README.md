# Zero-tolerance orientation verification

Production source: [70713069947e93ef829e329f007cb109fb53d756](https://github.com/Afloat16/manifold/commit/70713069947e93ef829e329f007cb109fb53d756), based directly on upstream `a945474eafae5e64c47d3a809d52be556985c607`. The source tree is `fa7b38d92a0c4132b2b08439dfa19889af41dbfd`, identical to the locally tested tree. This evidence branch is separate from production and contains no additional production change.

## Findings and limits

The zero-tolerance orientation path returns the computed determinant's sign without squaring it or calculating squared edge lengths. Nonzero tolerance keeps the original formula. The public Hull regression with side `1e-90` fails against the base library and passes after the change; its output intentionally differs. This fixes accidental collinearity from intermediate underflow, but does not make determinant arithmetic exact or solve underflow/overflow in the determinant itself. Signed zero, ordinary and extreme finite scales, repeated points, collinearity, positive tolerance, and Hull's rejection of nonfinite input are covered.

All 412 selected native tests passed, including the complete Boolean and BooleanComplex suites and the CrossSection/polygon/triangulation suites. Python bindings passed 146 tests with 1 skip. The recorded final library SHA-256 is `48cb995d40c511e60cbfbcd0813f1f169406370d016a76581157860ed9dcac20`; it matches the measured candidate binary.

The final benchmark uses 20 public API cases, five alternating fresh-process pairs, two warmups, eleven timed calls per case, and CPU affinity 8. Inputs are built outside the timed region. All measured complete output coordinate/order or triangle-index hashes, counts, hull areas, and unchanged inputs match the base. The intentional tiny-scale behavior change is a separate regression test. The 8192-point raw circle Hull is 258.702 to 201.819 microseconds and the 100-circle profile is 517.731 to 369.562 microseconds. The 65536-point random cloud is about 1.3% slower and the small nonzero-tolerance annulus triangulation about 2.4% slower. These are serial CPU results, not general triangulation, parallel, or WebAssembly performance claims.

## Files and reproduction

- `files/manifold-orientation-new.json` records exact source/base/tree, test counts, limitations, and source/prefilled PR links.
- `files/manifold-orientation-dedup-summary.json` summarizes all 83 authored PRs, all 133 fork branches / 131 distinct heads and their actual CCW source, relevant upstream patch sets and review comments. No submitted zero-tolerance shortcut was found. The complete source/patch/comment audit is stored losslessly at `audit/manifold-orientation-dedup.json` inside `raw-results.tar.xz`.
- `files/manifold-orientation-summary-final.json` is the final 20-case summary. `raw-results.tar.xz` includes all ten final process outputs (`raw/manifold-orientation-final-*`), the earlier 16-case runs and available pilot outputs. Earlier measurements are retained for transparency and are not mixed into the final aggregate.
- `artifact-manifest.json` gives byte counts and SHA-256 for every readable file and every archived raw JSON file. Archive extraction and hashes were checked before publishing.
- The baseline failure log is an expected regression failure. The final native and Python logs contain passing results.

Build both revisions with GCC 14.2.0, Release, and `MANIFOLD_PAR=OFF`. The driver expects the candidate repository/build at `manifold/build/src` and a baseline shared library at `manifold-baseline/libmanifold.so.3`, next to the two scripts. With those directories prepared, compile the public API benchmark and run the driver:

```sh
g++ -std=c++17 -O3 -I manifold/include -I manifold/build/include benchmark_manifold_orientation.cpp -L manifold/build/src -lmanifold -o benchmark_manifold_orientation
python run_manifold_orientation.py
```

Native selection:

```sh
build/test/manifold_test --gtest_filter='CrossSection*:*Triangulat*:*Polygon*:Utils.CCWZeroTolerance:Boolean.*:BooleanComplex.*'
```

The driver records wall and thread CPU samples and asserts result equality before writing its final summary. Machine-dependent timings should not be used as test pass/fail thresholds.
