import hashlib
import json
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parent
runs = {}
for name, library in [("baseline", root / "manifold-baseline"),
                      ("candidate", root / "manifold/build/src")]:
    output = subprocess.check_output(
        ["taskset", "-c", "8", str(root / "benchmark_manifold_import_alloc"),
         "1", str(root / ("manifold-import-exact-" + name))],
        env={**os.environ, "LD_LIBRARY_PATH": str(library)},
    )
    (root / f"manifold-import-allocation-{name}.json").write_bytes(output)
    runs[name] = json.loads(output)
    print(name, "done", flush=True)

rows = []
for baseline, candidate in zip(runs["baseline"], runs["candidate"]):
    name = baseline["name"]
    paths = [root / f"manifold-import-exact-{variant}-{name}.bin"
             for variant in ("baseline", "candidate")]
    original, changed = [path.read_bytes() for path in paths]
    assert original == changed, name
    row = {
        "name": name, "exact_equal": True, "output_bytes": len(original),
        "sha256": hashlib.sha256(original).hexdigest(),
        "baseline_malloc_calls": baseline["malloc_calls"],
        "candidate_malloc_calls": candidate["malloc_calls"],
        "baseline_requested_malloc_bytes": baseline["requested_malloc_bytes"],
        "candidate_requested_malloc_bytes": candidate["requested_malloc_bytes"],
    }
    rows.append(row)
    print(name, row["baseline_requested_malloc_bytes"],
          row["candidate_requested_malloc_bytes"], flush=True)
    for path in paths:
        path.unlink()

(root / "manifold-import-allocation-exact.json").write_text(json.dumps({
    "rows": rows, "all_full_exports_byte_identical": True,
    "scope": "Separate process per variant, one allocation-counted public constructor after warmup and one timing/control call. glibc malloc/calloc/realloc cumulative requested bytes, including calls from C++ new; not live allocation size or peak RSS. Native single-threaded build.",
    "exact_comparison": "Every complete MeshGL64 export is serialized with array lengths, compared byte-for-byte across baseline/candidate and SHA-256 recorded; reproducible temporary binary exports are then removed.",
}, indent=2) + "\n")
