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
        env = {**os.environ, "LD_LIBRARY_PATH": str(libraries[name])}
        output = subprocess.check_output(
            ["taskset", "-c", "8", str(root / "benchmark_manifold_import"), "11"], env=env
        )
        (root / f"manifold-import-final-{name}-{pair}.json").write_bytes(output)
        results[name].append(json.loads(output))
        print(name, pair, "done", flush=True)
keys = ("name", "precision", "input_vertices", "input_triangles", "num_properties",
        "input_hash", "output_hash", "output_vertices", "output_triangles", "volume", "area")
rows = []
for index, original in enumerate(results["baseline"][0]):
    for name, runs in results.items():
        for run in runs:
            assert all(run[index][key] == original[key] for key in keys), (name, original["name"])
    row = {key: original[key] for key in keys}
    for key in ("median_us", "median_cpu_us", "new_calls", "requested_new_bytes"):
        row[key] = {name: [run[index][key] for run in runs] for name, runs in results.items()}
    for key, alias in (("median_us", "us"), ("median_cpu_us", "cpu_us"), ("requested_new_bytes", "new_bytes")):
        for name in libraries:
            row[name + "_" + alias] = statistics.median(row[key][name])
    row["speedup"] = row["baseline_us"] / row["candidate_us"]
    row["cpu_speedup"] = row["baseline_cpu_us"] / row["candidate_cpu_us"]
    rows.append(row)
summary = {
    "fresh_process_pairs": 5, "warmups": 2, "repetitions_per_process": 11, "affinity": [8],
    "base_sha": "a945474eafae5e64c47d3a809d52be556985c607",
    "build": "GCC 14.2.0 Release MANIFOLD_PAR=OFF",
    "timed_scope": "Complete public Manifold(MeshGL/MeshGL64) constructor plus Status; prepared input, validation and output export outside timing.",
    "allocation_scope": "Separate constructor/Status sample after timing, instrumented C++ operator new/new[]. Cumulative requested bytes only; excludes malloc, aligned new, and is not peak RSS.",
    "full_mesh_field_hashes_identical": True, "input_arrays_unchanged": True,
    "library_sha256": {name: hashlib.sha256((path / "libmanifold.so.3").read_bytes()).hexdigest()
                       for name, path in libraries.items()},
    "workloads": rows,
}
(root / "manifold-import-summary-final.json").write_text(json.dumps(summary, indent=2) + "\n")
for row in rows:
    print(row["name"], row["baseline_us"], row["candidate_us"], row["speedup"], "CPU", row["cpu_speedup"], "NEW", row["baseline_new_bytes"], row["candidate_new_bytes"], flush=True)
