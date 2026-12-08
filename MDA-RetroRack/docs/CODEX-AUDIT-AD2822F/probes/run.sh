#!/usr/bin/env bash
set -uo pipefail
source /workspace/scratch/mda-native-env.sh
export DISPLAY=":$(cat /workspace/scratch/mda-ad2822/display)"
build=/workspace/scratch/mda-ad2822/native
logs=/workspace/scratch/mda-ad2822/results
mkdir -p "$logs"
module="$build/MdaRetroRack_artefacts/Release/VST3/125A MDA RetroRack.vst3/Contents/x86_64-linux/125A MDA RetroRack.so"
[[ -s "$module" && -x "$build/mda_vst3_host" ]] || exit 2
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
for mode in rates recall-order looplex-lifecycle looplex-recall beatbox-recall active-record-save atomic-save offsets automation-ramp automation-isolation automation-endpoints automation-publication vocinput-recall callback-timing all-effects native-editor master-recall output-trim module-bypass-lifecycle activation-guard callback-ownership audit-callback-reentry audit-known-findings audit-host-text audit-original-engagement audit-subsynth-bass audit-vocinput-tracking audit-dsp-batch audit-882 audit-loop-882 codex-corrections; do
  run host "$mode" "$build/mda_vst3_host" "$module" "$mode"
done
for attempt in {1..100}; do test -x "$build/mda_gui_audit" && break; sleep 2; done
run gui findings "$build/mda_gui_audit"
for mode in coverage meter-882 resource save-path layout; do
  run gui "$mode" "$build/mda_gui_audit" "$mode"
done
run external validator /workspace/scratch/mda-validator/bin/Release/validator "${module%/Contents/*}"
run independent transport /workspace/scratch/mda-host-transport "$module"
run independent bypass /workspace/scratch/mda-host-bypass-partition "$module"
run independent order /workspace/scratch/mda-ad2822/noncommuting-order "$module"
f=$(mktemp -d /workspace/scratch/mda-ad2822/state-fixture.XXXXXX)
run independent public-state /workspace/scratch/mda-state-probes/public_state "$module" "$f/state.mda"
