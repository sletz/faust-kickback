#!/bin/bash
# Six suites of faustcheck on the programs of faustcheck.json, some at a time: `scripts/check.sh [JOBS]`. The programs of dsp/ are silent
# without a host: tests/beat.dsp plays, and is the one that `long`, `sr` and `precision` listen to.
cd "$(dirname "$0")/.." && mkdir -p build
suite() {
  local out="build/check-$1-${2//|/-}.txt"
  python3 -m faustcheck "$1" faustcheck.json -k "$2" > "$out" 2>&1
  local code=$?
  grep -E "^\[(fail|$1)|not judged|failed|Error" "$out" | cut -c1-250
  return $code
}
export -f suite
printf '%s\n' jumps:kickback extremes:kickback long:beat 'jumps:kit80|beat' 'extremes:kit80|beat' sr:beat precision:beat 'reinit:.' |
  xargs -P "${1:-4}" -I{} bash -c 'suite "${0%%:*}" "${0#*:}"' {}
