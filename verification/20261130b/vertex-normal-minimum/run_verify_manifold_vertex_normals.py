import hashlib
import json
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parent
scenarios = {
    "seq": (1, "4", "verify_manifold_vertex_normals_seq", "manifold-baseline", "manifold-vertex-normal-seq"),
    "tbb1": (1, "4", "verify_manifold_vertex_normals_tbb", "manifold-vertex-normal-tbb-base", "manifold/build-tbb/src"),
    "tbb4": (4, "2-5", "verify_manifold_vertex_normals_tbb", "manifold-vertex-normal-tbb-base", "manifold/build-tbb/src"),
}
all_results = {}
for scenario, (threads, affinity, binary, baseline, candidate) in scenarios.items():
    results = {}
    for name, library in [("baseline", baseline), ("candidate", candidate)]:
        prefix = root / f"manifold-vertex-normal-exact-{scenario}-{name}"
        output = subprocess.check_output(
            ["taskset", "-c", affinity, str(root / binary), str(threads), str(prefix)],
            env={**os.environ, "LD_LIBRARY_PATH": str(root / library)},
        )
        (root / f"manifold-vertex-normal-exact-{scenario}-{name}.json").write_bytes(output)
        results[name] = json.loads(output)
        print(scenario, name, "done", flush=True)
    rows = []
    assert results["baseline"] == results["candidate"]
    for row in results["baseline"]:
        name = row["name"]
        files = [root / f"manifold-vertex-normal-exact-{scenario}-{variant}-{name}.bin"
                 for variant in ("baseline", "candidate")]
        original, changed = [path.read_bytes() for path in files]
        assert original == changed, (scenario, name)
        record = {**row, "sha256": hashlib.sha256(original).hexdigest(), "byte_identical": True}
        rows.append(record)
        for path in files:
            path.unlink()
    all_results[scenario] = rows
    (root / 'manifold-vertex-normal-exact-summary.json').write_text(json.dumps({
        'scenarios': all_results,
        'scope': 'Production internal MeshGL64 constructor and WarpBatch expose complete position/vertex-normal/face-normal buffers; 8 repetitions each must be byte identical. Then complete public export and an actual public Boolean subtraction/export are appended. Full serialized state is compared byte-for-byte between baseline and candidate; SHA256 and byte count retained, temporary binaries removed.',
    }, indent=2) + '\n')

for scenario, rows in all_results.items():
    for row in rows:
        other = next(item for item in all_results['seq'] if item['name'] == row['name'])
        assert other['sha256'] == row['sha256'], ('cross-policy', scenario, row['name'])
print('All 12 states identical across baseline/candidate and seq/TBB1/TBB4, including 8 repeated normals and full downstream Boolean exports.', flush=True)
