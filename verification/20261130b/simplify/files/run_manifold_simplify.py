import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess

root = Path(__file__).resolve().parent
libraries = {"baseline": root / "manifold-baseline", "candidate": root / "manifold/build/src"}
results = {name: [] for name in libraries}
for pair in range(5):
    for name in (libraries if pair % 2 == 0 else reversed(libraries)):
        output = subprocess.check_output(
            ["taskset", "-c", "8", str(root / "benchmark_manifold_simplify"), "11"],
            env={**os.environ, "LD_LIBRARY_PATH": str(libraries[name])},
        )
        (root / f"manifold-simplify-final-{name}-{pair}.json").write_bytes(output)
        results[name].append(json.loads(output))
        print(name, pair, "done", flush=True)

rows = []
geometry_keys = ("name", "tolerance", "input_vertices", "input_hash", "contours", "vertices", "area", "output_hash")
for index, original in enumerate(results["baseline"][0]):
    for runs in results.values():
        for run in runs:
            assert all(run[index][key] == original[key] for key in geometry_keys), original["name"]
    row = {key: original[key] for key in geometry_keys}
    for key in ("median_us", "median_cpu_us", "new_calls", "requested_new_bytes"):
        row[key] = {name: [run[index][key] for run in runs] for name, runs in results.items()}
    row["baseline_us"] = statistics.median(row["median_us"]["baseline"])
    row["candidate_us"] = statistics.median(row["median_us"]["candidate"])
    row["baseline_cpu_us"] = statistics.median(row["median_cpu_us"]["baseline"])
    row["candidate_cpu_us"] = statistics.median(row["median_cpu_us"]["candidate"])
    row["speedup"] = row["baseline_us"] / row["candidate_us"]
    row["cpu_speedup"] = row["baseline_cpu_us"] / row["candidate_cpu_us"]
    rows.append(row)

summary = {
    "fresh_process_pairs": 5, "warmups": 2, "repetitions_per_process": 11, "affinity": [8],
    "base_sha": "a945474eafae5e64c47d3a809d52be556985c607",
    "build": "GCC 14.2.0 Release MANIFOLD_PAR=OFF",
    "complete_output_coordinate_hashes_identical": True, "input_hashes_unchanged": True,
    "allocation_scope": "Ordinary C++ new/new[] requested bytes, not peak RSS; excludes malloc/aligned new.",
    "library_sha256": {name: hashlib.sha256((path / "libmanifold.so.3").read_bytes()).hexdigest()
                       for name, path in libraries.items()},
    "workloads": rows,
}
(root / "manifold-simplify-summary-final.json").write_text(json.dumps(summary, indent=2) + "\n")
for row in rows:
    print(row["name"], row["baseline_us"], row["candidate_us"], row["speedup"], "CPU", row["cpu_speedup"], flush=True)
