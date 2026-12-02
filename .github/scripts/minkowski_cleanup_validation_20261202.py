import json
import os
from pathlib import Path
import re
import subprocess
import time

SOURCE = "7ea9961401cf3cb13fd58d83dfdca2c986eb91c0"
TREE = "8f080335353b86fa965b8dbe6da54872b9fb639b"
FILTER = "*Minkowski*:Precision.*:Context.*"
root = Path(os.environ["GITHUB_WORKSPACE"]) / "source"
build = Path(os.environ["RUNNER_TEMP"]) / ("minkowski-build-" + os.environ["MODE"])
results = Path(os.environ["GITHUB_WORKSPACE"]) / "minkowski-results"
results.mkdir(exist_ok=True)
report = {"source": SOURCE, "tree": TREE, "mode": os.environ["MODE"], "commands": [], "guards": []}


def git(*args):
    return subprocess.check_output(["git", *args], cwd=root, text=True).strip()


def guard(phase):
    actual = {"phase": phase, "head": git("rev-parse", "HEAD"),
              "tree": git("rev-parse", "HEAD^{tree}"),
              "clean": git("status", "--porcelain", "--untracked-files=all") == "",
              "index_matches": git("write-tree") == TREE}
    report["guards"].append(actual)
    print("SOURCE_GUARD " + json.dumps(actual), flush=True)
    if actual["head"] != SOURCE or actual["tree"] != TREE or not actual["clean"] or not actual["index_matches"]:
        raise RuntimeError("source guard failed")


def run(label, argv, capture=False):
    print("COMMAND " + json.dumps({"label": label, "argv": argv}), flush=True)
    start = time.monotonic()
    completed = subprocess.run(argv, cwd=root, text=True,
                               stdout=subprocess.PIPE if capture else None,
                               stderr=subprocess.STDOUT if capture else None)
    if capture:
        print(completed.stdout, end="", flush=True)
        (results / (label + ".log")).write_text(completed.stdout)
    record = {"label": label, "argv": argv, "exit": completed.returncode,
              "seconds": round(time.monotonic() - start, 3)}
    report["commands"].append(record)
    print("RESULT " + json.dumps(record), flush=True)
    if completed.returncode:
        raise RuntimeError("command failed: " + label)
    return completed


try:
    guard("initial")
    run("compiler", ["g++", "--version"])
    run("format", ["clang-format", "--dry-run", "--Werror", "src/minkowski.cpp"])
    run("configure", ["cmake", "-S", str(root), "-B", str(build), "-G", "Ninja",
                      "-DCMAKE_BUILD_TYPE=Release", "-DMANIFOLD_TEST=ON", "-DMANIFOLD_CBIND=ON",
                      "-DMANIFOLD_PYBIND=OFF", "-DMANIFOLD_DOWNLOADS=OFF", "-DMANIFOLD_STRICT=ON",
                      "-DMANIFOLD_PAR=" + os.environ["PARALLEL"],
                      "-DMANIFOLD_DEBUG=" + os.environ["DEBUG"],
                      "-DMANIFOLD_ASSERT=" + os.environ["DEBUG"]])
    run("build", ["cmake", "--build", str(build), "--parallel", "2", "--target", "manifold_test"])
    guard("before-tests")
    done = run("minkowski-precision-context", [str(build / "test/manifold_test"), "--gtest_filter=" + FILTER], capture=True)
    passed = re.findall(r"\[  PASSED  \] (\d+) tests?\.", done.stdout)
    if len(passed) != 1 or int(passed[0]) == 0:
        raise RuntimeError("test success count missing")
    report["tests_passed"] = int(passed[0])
    for name in ["MinkowskiEmptyIdentityPreservesPayload", "MinkowskiEmptyIdentityContextsAndErrors", "MinkowskiBothEmptyKeepsSourceMetadataAndPrecision"]:
        if not re.search(r"\[       OK \] Manifold\." + name + r" \(", done.stdout):
            raise RuntimeError("required original regression did not pass: " + name)
    report["success"] = True
except BaseException as error:
    report["success"] = False
    report["error"] = str(error)
    raise
finally:
    try:
        guard("final")
    finally:
        (results / "summary.json").write_text(json.dumps(report, indent=2) + "\n")
        print("FINAL_SUMMARY " + json.dumps(report), flush=True)
