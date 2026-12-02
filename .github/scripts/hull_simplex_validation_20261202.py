import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

SOURCE = "83dd9a44ca6907742f1784e0005510fc84a0f866"
TREE = "10a86338714171f42d3c5605c2b7b923c87f120d"
OLD_PR = "0cd13a61c057bb8c12a7156ee7faf63041f4ab40"
MASTER = "c159dccef6bd598ae8385f0fc7421b9080d681d5"
TEST = "Hull.NearCoplanarSimplexVerticesAreNotReinserted"
root = Path(os.environ["GITHUB_WORKSPACE"]) / "source"
build = Path(os.environ["RUNNER_TEMP"]) / ("hull-build-" + os.environ["MODE"])
result_dir = Path(os.environ["GITHUB_WORKSPACE"]) / "hull-results"
result_dir.mkdir(exist_ok=True)
report = {"source": SOURCE, "tree": TREE, "mode": os.environ["MODE"], "commands": [], "guards": []}


def git(*args):
    return subprocess.check_output(["git", *args], cwd=root, text=True).strip()


def guard(phase):
    got = {"phase": phase, "head": git("rev-parse", "HEAD"),
           "tree": git("rev-parse", "HEAD^{tree}"),
           "clean": git("status", "--porcelain", "--untracked-files=all") == "",
           "index_matches": git("write-tree") == TREE}
    report["guards"].append(got)
    print("SOURCE_GUARD " + json.dumps(got), flush=True)
    if got["head"] != SOURCE or got["tree"] != TREE or not got["clean"] or not got["index_matches"]:
        raise RuntimeError("source guard failed")


def run(label, argv, capture=False, expected_failure=False):
    print("COMMAND " + json.dumps({"label": label, "argv": argv}), flush=True)
    start = time.monotonic()
    done = subprocess.run(argv, cwd=root, text=True,
                          stdout=subprocess.PIPE if capture else None,
                          stderr=subprocess.STDOUT if capture else None)
    if capture:
        print(done.stdout, end="", flush=True)
        (result_dir / (label + ".log")).write_text(done.stdout)
    record = {"label": label, "argv": argv, "exit": done.returncode,
              "seconds": round(time.monotonic() - start, 3),
              "expected_failure": expected_failure}
    report["commands"].append(record)
    print("RESULT " + json.dumps(record), flush=True)
    if expected_failure:
        if done.returncode == 0 or "[  FAILED  ] " + TEST not in done.stdout:
            raise RuntimeError("control did not fail the intended regression: " + label)
    elif done.returncode:
        raise RuntimeError("command failed: " + label)
    return done


def build_tests(label):
    run(label, ["cmake", "--build", str(build), "--parallel", "2", "--target", "manifold_test"])


production = root / "src/quickhull.cpp"
candidate = production.read_bytes()
report["quickhull_sha256"] = hashlib.sha256(candidate).hexdigest()
try:
    guard("initial")
    run("compiler", ["g++", "--version"])
    run("format", ["clang-format", "--dry-run", "--Werror", "src/quickhull.cpp", "test/hull_test.cpp"])
    run("configure", ["cmake", "-S", str(root), "-B", str(build), "-G", "Ninja",
                      "-DCMAKE_BUILD_TYPE=Release", "-DMANIFOLD_TEST=ON", "-DMANIFOLD_CBIND=ON",
                      "-DMANIFOLD_PYBIND=OFF", "-DMANIFOLD_DOWNLOADS=OFF", "-DMANIFOLD_STRICT=ON",
                      "-DMANIFOLD_PAR=" + os.environ["PARALLEL"],
                      "-DMANIFOLD_DEBUG=" + os.environ["DEBUG"],
                      "-DMANIFOLD_ASSERT=" + os.environ["DEBUG"]])
    build_tests("build-candidate")
    executable = str(build / "test/manifold_test")
    run("candidate-regression", [executable, "--gtest_filter=" + TEST], capture=True)
    for label, revision in [("old-pr", OLD_PR), ("master", MASTER)]:
        production.write_bytes(subprocess.check_output(["git", "show", revision + ":src/quickhull.cpp"], cwd=root))
        try:
            build_tests("build-control-" + label)
            run("control-" + label, [executable, "--gtest_filter=" + TEST], capture=True, expected_failure=(label == "master" or os.environ["DEBUG"] == "ON"))
        finally:
            production.write_bytes(candidate)
            guard("restored-after-" + label)
    build_tests("build-restored-candidate")
    run("hull-and-minkowski", [executable, "--gtest_filter=Hull.*:*Minkowski*"], capture=True)
    run("complete-cpp-suite", ["ctest", "--test-dir", str(build), "--output-on-failure", "--parallel", "2"], capture=True)
    report["success"] = True
except BaseException as error:
    report["success"] = False
    report["error"] = str(error)
    raise
finally:
    production.write_bytes(candidate)
    try:
        guard("final")
    finally:
        (result_dir / "summary.json").write_text(json.dumps(report, indent=2) + "\n")
        print("FINAL_SUMMARY " + json.dumps(report), flush=True)
