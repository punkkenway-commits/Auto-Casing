#!/bin/bash
# North Sea PPFG validation runner.
# usage: tests/validation/run_force.sh <tool.html> <las_dir> <work_dir> [parallel jobs, default 4]
# work_dir must hold params.tsv and <well>.tests.json from make_force_inputs.py.
# Writes <well>.dump.json (fp_dump_all.js: every K method, uncalibrated) and
# <well>.json (fp_lot_seq.js: K from the tests and the sequential calibrated prediction).
H=$(realpath "$1"); L=$(realpath "$2"); O=$(realpath "$3"); J=${4:-4}
D=$(cd "$(dirname "$0")" && pwd)
run(){
  IFS=$'\t' read -r w wd ag <<< "$1"
  node "$D/fp_dump_all.js" "$H" "$L/$w.las" "$O/$w.dump.json" "$wd" "$ag" > "$O/$w.dump.log" 2>&1 || echo "FAIL dump $w"
  node "$D/fp_lot_seq.js" "$H" "$L/$w.las" "$O/$w.json" "$wd" "$ag" "$O/$w.tests.json" > "$O/$w.log" 2>&1 || echo "FAIL lot $w"
}
export -f run; export H L O D
tr '\n' '\0' < "$O/params.tsv" | xargs -0 -P "$J" -I{} bash -c 'run "$@"' _ {}
