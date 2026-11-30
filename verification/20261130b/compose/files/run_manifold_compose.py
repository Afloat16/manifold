import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess

root = Path(__file__).resolve().parent
libraries = {"baseline": root / "manifold-baseline", "candidate": root / "manifold/build/src"}
results = {name: [] for name in libraries}
memory_cases = ["plain_eight_spheres_128", "smooth_eight_spheres_64"]
memory = {case: {name: [] for name in libraries} for case in memory_cases}

for pair in range(5):
    for name in (libraries if pair % 2 == 0 else reversed(libraries)):
        env = {**os.environ, "LD_LIBRARY_PATH": str(libraries[name])}
        output = subprocess.check_output(
            ["taskset", "-c", "8", str(root / "benchmark_manifold_compose"), "11"], env=env
        )
        (root / f"manifold-compose-final-{name}-{pair}.json").write_bytes(output)
        results[name].append(json.loads(output))
        for case in memory_cases:
            output = subprocess.check_output(
                ["taskset", "-c", "8", str(root / "benchmark_manifold_compose"), "memory", case], env=env
            )
            (root / f"manifold-compose-memory-{case}-{name}-{pair}.json").write_bytes(output)
            memory[case][name].append(json.loads(output)[0])
        print(name, pair, "done", flush=True)

geometry_keys = ("name", "input_triangles", "inputs_have_tangents", "output_vertices",
                 "output_triangles", "geometry_hash", "input_geometry_hashes", "input_tangent_hashes")

def validate(baseline, candidate):
    assert all(baseline[k] == candidate[k] for k in geometry_keys), baseline["name"]
    if baseline["inputs_have_tangents"]:
        assert baseline["tangent_hash"] == candidate["tangent_hash"], baseline["name"]
        assert baseline["tangent_scalars"] == candidate["tangent_scalars"]
    else:
        assert baseline["tangents_all_zero"] and candidate["tangent_scalars"] == 0

rows = []
for index, original in enumerate(results["baseline"][0]):
    for name, runs in results.items():
        for run in runs:
            assert all(run[index][key] == original[key] for key in geometry_keys), original["name"]
    for baseline, candidate in zip(results["baseline"], results["candidate"]):
        validate(baseline[index], candidate[index])
    row = {key: original[key] for key in geometry_keys}
    for key in ("median_us", "median_cpu_us", "tangent_scalars"):
        row[key] = {name: [run[index][key] for run in runs] for name, runs in results.items()}
    row["baseline_us"] = statistics.median(row["median_us"]["baseline"])
    row["candidate_us"] = statistics.median(row["median_us"]["candidate"])
    row["speedup"] = row["baseline_us"] / row["candidate_us"]
    rows.append(row)

memory_rows = []
for case, runs in memory.items():
    for baseline, candidate in zip(runs["baseline"], runs["candidate"]):
        validate(baseline, candidate)
    row = {"name": case}
    for key in ("input_peak_rss_kib", "union_export_peak_rss_kib"):
        row[key] = {name: [run[key] for run in values] for name, values in runs.items()}
    row["baseline_peak_kib"] = statistics.median(row["union_export_peak_rss_kib"]["baseline"])
    row["candidate_peak_kib"] = statistics.median(row["union_export_peak_rss_kib"]["candidate"])
    memory_rows.append(row)

summary = {
    "fresh_process_pairs": 5, "warmups": 2, "repetitions_per_process": 11, "affinity": [8],
    "base_sha": "a945474eafae5e64c47d3a809d52be556985c607",
    "build": "GCC 14.2.0 Release MANIFOLD_PAR=OFF",
    "timed_scope": "Fresh BatchBoolean(Add) evaluation and complete GetMeshGL64 export, from resolved input meshes.",
    "complete_mesh_fields_except_absent_tangents_identical": True,
    "existing_tangent_arrays_identical": True, "input_arrays_unchanged": True,
    "memory_scope": "Separate fresh process per case/pair, no warmup and one public union/export. ru_maxrss in Linux KiB; peak through input construction, union, and export.",
    "library_sha256": {name: hashlib.sha256((path / "libmanifold.so.3").read_bytes()).hexdigest()
                       for name, path in libraries.items()},
    "workloads": rows, "memory_workloads": memory_rows,
}
(root / "manifold-compose-summary-final.json").write_text(json.dumps(summary, indent=2) + "\n")
for row in rows:
    print(row["name"], row["baseline_us"], row["candidate_us"], row["speedup"], flush=True)
for row in memory_rows:
    print("MEMORY", row["name"], row["baseline_peak_kib"], row["candidate_peak_kib"], flush=True)
