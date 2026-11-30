import hashlib
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys

root = Path(__file__).resolve().parent
scenarios = {
    "seq": {"threads": 1, "affinity": "4", "binary": "benchmark_manifold_vertex_normals_seq",
            "baseline": "manifold-baseline", "candidate": "manifold-vertex-normal-seq"},
    "tbb1": {"threads": 1, "affinity": "4", "binary": "benchmark_manifold_vertex_normals_tbb",
             "baseline": "manifold-vertex-normal-tbb-base", "candidate": "manifold/build-tbb/src"},
    "tbb4": {"threads": 4, "affinity": "4-7", "binary": "benchmark_manifold_vertex_normals_tbb",
             "baseline": "manifold-vertex-normal-tbb-base", "candidate": "manifold/build-tbb/src"},
}
names = sys.argv[1:] or list(scenarios)
for scenario in names:
    config = scenarios[scenario]
    results = {"baseline": [], "candidate": []}
    for pair in range(5):
        for name in (results if pair % 2 == 0 else reversed(results)):
            output = subprocess.check_output(
                ["taskset", "-c", config["affinity"], str(root / config["binary"]),
                 "11", str(config["threads"])],
                env={**os.environ, "LD_LIBRARY_PATH": str(root / config[name])},
            )
            (root / f"manifold-vertex-normal-{scenario}-{name}-{pair}.json").write_bytes(output)
            results[name].append(json.loads(output))
            print(scenario, name, pair, "done", flush=True)
    keys = ("name", "threads", "triangles", "vertices", "input_hash", "output_hash")
    rows = []
    for i, original in enumerate(results["baseline"][0]):
        for name, runs in results.items():
            for run in runs:
                assert all(run[i][k] == original[k] for k in keys), (name, original["name"])
        row = {key: original[key] for key in keys}
        row["median_us"] = {name: [run[i]["median_us"] for run in runs] for name, runs in results.items()}
        row["baseline_us"] = statistics.median(row["median_us"]["baseline"])
        row["candidate_us"] = statistics.median(row["median_us"]["candidate"])
        row["speedup"] = row["baseline_us"] / row["candidate_us"]
        rows.append(row)
    summary = {
        "scenario": scenario, "config": config,
        "base_sha": "a945474eafae5e64c47d3a809d52be556985c607",
        "fresh_process_pairs": 5, "warmups": 2, "repetitions": 11,
        "all_full_mesh_hashes_identical": True,
        "timed_scope": "Complete public MeshGL64 constructor plus Status, nonlinear WarpBatch plus Status, or resolved GetMeshGL64 export control. Input generation, exports used for verification, and hashing outside timing.",
        "timing_note": "Wall time is the primary measure. Raw calling-thread CPU times intentionally exclude TBB worker CPU and must not be interpreted as total parallel CPU cost.",
        "library_sha256": {name: hashlib.sha256((root / config[name] / "libmanifold.so.3").read_bytes()).hexdigest()
                           for name in results},
        "workloads": rows,
    }
    (root / f"manifold-vertex-normal-{scenario}-summary.json").write_text(json.dumps(summary, indent=2) + "\n")
    for row in rows:
        print(scenario, row["name"], row["baseline_us"], row["candidate_us"], row["speedup"], flush=True)
