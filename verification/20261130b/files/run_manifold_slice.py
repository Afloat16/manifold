"""Compare identical public Slice callers against baseline and changed libraries."""

import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess

root = Path(__file__).resolve().parent
libraries = {
    "baseline": root / "manifold-baseline",
    "candidate": root / "manifold/build/src",
}
results = {name: [] for name in libraries}
for pair in range(5):
    for name in (libraries if pair % 2 == 0 else reversed(libraries)):
        env = {**os.environ, "LD_LIBRARY_PATH": str(libraries[name])}
        output = subprocess.check_output(
            ["taskset", "-c", "8", str(root / "benchmark_manifold_slice"), "21"],
            env=env,
        )
        (root / f"manifold-slice-final-{name}-{pair}.json").write_bytes(output)
        data = json.loads(output)
        results[name].append(data)
        print(name, pair, len(data), "workloads", flush=True)

rows = []
geometry_keys = ("name", "triangles", "contours", "vertices", "area", "canonical_hash")
for index, original in enumerate(results["baseline"][0]):
    for name, runs in results.items():
        for run in runs:
            assert all(run[index][key] == original[key] for key in geometry_keys)
    wall = {
        name: statistics.median(run[index]["median_us"] for run in runs)
        for name, runs in results.items()
    }
    rows.append({
        **{key: original[key] for key in geometry_keys},
        "baseline_us": wall["baseline"],
        "candidate_us": wall["candidate"],
        "speedup": wall["baseline"] / wall["candidate"],
        "raw_order_equal": all(
            run[index]["raw_hash"] == original["raw_hash"]
            for runs in results.values() for run in runs
        ),
        "new_calls": {
            name: [run[index]["new_calls"] for run in runs]
            for name, runs in results.items()
        },
        "requested_new_bytes": {
            name: [run[index]["requested_new_bytes"] for run in runs]
            for name, runs in results.items()
        },
    })

summary = {
    "fresh_process_pairs": 5,
    "warmups": 2,
    "repetitions_per_process": 21,
    "affinity": [8],
    "build": "GCC 14.2.0, Release, MANIFOLD_PAR=OFF",
    "base_sha": "a945474eafae5e64c47d3a809d52be556985c607",
    "canonical_complete_coordinates_identical": True,
    "canonicalization": "Rotate each ring to its lexicographically least cyclic sequence and sort rings; never reverse a ring.",
    "allocation_scope": "Ordinary C++ new/new[] calls and requested bytes during one warmed public Slice call; excludes malloc/aligned-new and is not peak RSS.",
    "library_sha256": {
        name: hashlib.sha256((path / "libmanifold.so.3").read_bytes()).hexdigest()
        for name, path in libraries.items()
    },
    "workloads": rows,
}
(root / "manifold-slice-summary-final.json").write_text(json.dumps(summary, indent=2) + "\n")
for row in rows:
    print(row["name"], row["baseline_us"], row["candidate_us"], row["speedup"], row["raw_order_equal"])
