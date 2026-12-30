#!/usr/bin/env bash
# Builds tests/host.yaml as a program for this computer and checks, over three runs,
# that the component learns, predicts, saves, restores and forgets.
# Needs esphome on PATH (pip install esphome). Linux or macOS.
#
#   tests/run_host_tests.sh [build_dir]
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
build="${1:-$here/.esphome/build/sefr-host}"
program="$build/.pioenvs/sefr-host/program"
min_accuracy=0.85

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
# Saved models go here, not to ~/.esphome/prefs
export ESPHOME_PREFDIR="$work/prefs"
mkdir -p "$ESPHOME_PREFDIR"

failures=0
fail() {
  echo "FAIL: $*"
  failures=$((failures + 1))
}

compile() {  # compile <teach_ticks> <reset_at_end>
  if ! esphome -s build_path "$build" -s teach_ticks "$1" -s reset_at_end "$2" \
    compile "$here/host.yaml" >"$work/build.log" 2>&1; then
    cat "$work/build.log"
    exit 1
  fi
}

run() {  # run <name>; the program exits by itself, perl's alarm stops a hung run
  perl -e 'alarm shift; exec @ARGV' 120 "$program" >"$work/$1.log" 2>&1 || true
  # Drop the colour codes from the log
  sed -e $'s/\x1b\\[[0-9;]*m//g' "$work/$1.log" | grep -E "SEFR_TEST|Restored" >"$work/$1.out" || true
  echo "== $1"
  cat "$work/$1.out"
}

expect() {  # expect <run> <text>
  grep -qF -- "$2" "$work/$1.out" || fail "$1: expected '$2'"
}

accuracy_at_least() {  # accuracy_at_least <run> <minimum>
  local accuracy
  accuracy="$(sed -n 's/.*SEFR_TEST accuracy=\([0-9.]*\).*/\1/p' "$work/$1.out")"
  if [ -z "$accuracy" ] || ! awk -v a="$accuracy" -v m="$2" 'BEGIN { exit !(a >= m) }'; then
    fail "$1: accuracy '${accuracy}' below $2"
  fi
}

echo "== configuration checks"
if esphome config "$here/invalid/host_too_big.yaml" >"$work/too_big.log" 2>&1; then
  fail "invalid/host_too_big.yaml passed validation"
elif ! grep -q "can save at most 255" "$work/too_big.log"; then
  cat "$work/too_big.log"
  fail "invalid/host_too_big.yaml failed for another reason"
else
  echo "a model too big for the host store is rejected"
fi
# ESPHome adds up the ESP8266's saved values when it generates the code; no toolchain needed
if esphome -s build_path "$work/esp8266" compile --only-generate \
  "$here/invalid/esp8266_too_big.yaml" >"$work/too_big_8266.log" 2>&1; then
  fail "invalid/esp8266_too_big.yaml was accepted"
elif ! grep -q "ESP8266 flash store" "$work/too_big_8266.log"; then
  cat "$work/too_big_8266.log"
  fail "invalid/esp8266_too_big.yaml failed for another reason"
else
  echo "a model too big for the ESP8266 flash store is rejected"
fi
if esphome config "$here/invalid/off_option_clash.yaml" >"$work/clash.log" 2>&1; then
  fail "invalid/off_option_clash.yaml passed validation"
elif ! grep -q "is also a class name" "$work/clash.log"; then
  cat "$work/clash.log"
  fail "invalid/off_option_clash.yaml failed for another reason"
else
  echo "a class named like the select's off option is rejected"
fi

# 1. Teach for 750 ticks, then predict for 750
compile 750 false
run teach
accuracy_at_least teach "$min_accuracy"
expect teach "evaluated=750 samples=750"
expect teach "teach_action=ok"
expect teach "teach_select=ok"
expect teach "stop_action=ok"
expect teach "after_learn samples=751"

# 2. No teaching: the model must come back from the saved preferences
compile 0 true
run restore
expect restore "Restored a model with 751 samples"
accuracy_at_least restore "$min_accuracy"
expect restore "evaluated=750 samples=751"
expect restore "after_learn samples=752"
expect restore "after_button samples=0 prediction=cleared"
expect restore "after_reset samples=0"

# 3. The reset at the end of run 2 must have been saved too
run after_reset
expect after_reset "Restored a model with 0 samples"
expect after_reset "evaluated=0 samples=0"
expect after_reset "after_learn samples=1"

if [ "$failures" -ne 0 ]; then
  echo "$failures check(s) failed"
  exit 1
fi
echo "All host tests passed"
