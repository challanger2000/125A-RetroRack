#!/usr/bin/env bash
set -uo pipefail
source /workspace/scratch/mda-native-env.sh
export DISPLAY=":$(cat /workspace/scratch/mda-x-display)"
build=/workspace/scratch/mda-native
logs=/workspace/scratch/mda-fixture-logs
mkdir -p "$logs"
module="$build/MdaRetroRack_artefacts/Release/VST3/125A MDA RetroRack.vst3/Contents/x86_64-linux/125A MDA RetroRack.so"
[[ -s "$module" && -x "$build/mda_vst3_host" && -x "$build/mda_gui_audit" ]] || exit 2
sha256sum "$module" > "$logs/module.sha256"
printf "surface\tmode\texit\n" > "$logs/status.tsv"
run() {
  local surface=$1 mode=$2 rc=0
  shift 2
  timeout 150 "$@" > "$logs/$surface.$mode.log" 2>&1 || rc=$?
  printf '%s\t%s\t%s\n' "$surface" "$mode" "$rc" | tee -a "$logs/status.tsv"
  if ((rc)); then tail -n 8 "$logs/$surface.$mode.log"; fi
}
run host state "$build/mda_vst3_host" "$module"
for mode in rates recall-order looplex-lifecycle looplex-recall beatbox-recall atomic-save offsets automation-ramp automation-isolation automation-endpoints automation-publication vocinput-recall callback-timing all-effects native-editor master-recall output-trim module-bypass-lifecycle activation-guard callback-ownership audit-known-findings audit-host-text audit-original-engagement audit-subsynth-bass audit-882 audit-loop-882 reject editor; do
  run host "$mode" "$build/mda_vst3_host" "$module" "$mode"
done
run gui findings "$build/mda_gui_audit"
for mode in coverage meter-882 resource; do
  run gui "$mode" "$build/mda_gui_audit" "$mode"
done
awk -F '\t' 'NR>1 && $3!=0{bad=1} END{exit bad+0}' "$logs/status.tsv"
