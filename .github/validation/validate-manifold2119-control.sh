#!/usr/bin/env bash
set -euo pipefail

build=$(realpath "${1:?pass the configured build directory}")
mode=${2:?pass native or wasm}
case "$mode" in
  native|wasm) ;;
  *) echo "unknown runner: $mode" >&2; exit 2 ;;
esac
source_file=src/impl.cpp
saved=$(mktemp "$PWD/.obj-loop-source.XXXXXX")
control_log=$(mktemp "$PWD/.obj-loop-result.XXXXXX")
cp "$source_file" "$saved"
cleanup() {
  cp "$saved" "$source_file"
  rm -f "$saved" "$control_log"
}
trap cleanup EXIT

python3 - <<'PY'
from pathlib import Path
p = Path('src/impl.cpp')
text = p.read_text()
before = '  while (stream.good()) {'
assert text.count(before) == 1
p.write_text(text.replace(before, '  while (!stream.eof()) {'))
PY
cmake --build "$build" --target manifold_test --parallel 2

set +e
(
  cd "$build/test"
  if [[ "$mode" == wasm ]]; then
    timeout 10 node ./manifold_test.js --gtest_filter=Manifold.ObjReadFailureState
  else
    timeout 10 ./manifold_test --gtest_filter=Manifold.ObjReadFailureState
  fi
) >"$control_log" 2>&1
result=$?
set -e
cat "$control_log"
if [[ "$result" != 124 ]]; then
  echo "Expected old reader to time out with status 124; got $result" >&2
  exit 1
fi
echo "Old reader loop timed out at the nonthrowing failure regression (expected 124)."

cp "$saved" "$source_file"
git diff --exit-code HEAD -- "$source_file"
cmake --build "$build" --target manifold_test --parallel 2
(
  cd "$build/test"
  if [[ "$mode" == wasm ]]; then
    node ./manifold_test.js --gtest_filter='Manifold.Obj*'
  else
    ./manifold_test --gtest_filter='Manifold.Obj*'
  fi
)
