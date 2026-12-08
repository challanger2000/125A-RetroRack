from pathlib import Path
import re
import subprocess
import tempfile

product = Path("/workspace/retro-mda-ad2822/MDA-RetroRack")
juce = Path("/workspace/scratch/mda-deps/JUCE")
cmake = "/workspace/125A-RetroRack/build-tools/cmake/cmake/data/bin/cmake"
expected = "dabd5ad13cd869cba41046947fffc8e5ce5cd662"
function = re.search(
    r"(?m)^[ ]{4}function\(mda_require_pin directory commit\).*?^[ ]{4}endfunction\(\)",
    (product / "CMakeLists.txt").read_text(),
    re.S | re.M,
).group()
with tempfile.TemporaryDirectory(prefix="mda-pin-control-") as directory:
    work = Path(directory)
    source = work / "JUCE"
    subprocess.run(["git", "clone", "-q", "--local", str(juce), str(source)], check=True)
    subprocess.run(["git", "-C", str(source), "checkout", "-q", "--detach", expected], check=True)
    script = work / "pin.cmake"

    def run_pin(pin):
        script.write_text(
            'find_package(Git REQUIRED)\n' + function +
            '\nmda_require_pin("' + str(source) + '" ' + pin + ')\n'
        )
        return subprocess.run([cmake, "-P", str(script)], capture_output=True, text=True)

    clean = run_pin(expected)
    wrong = run_pin("0" * 40)
    wrapper = source / "modules/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp"
    with wrapper.open("a") as out:
        out.write("\n// Test-only changed wrapper, same HEAD.\n")
    status = subprocess.check_output(
        ["git", "-C", str(source), "status", "--porcelain", "--untracked-files=no"],
        text=True,
    )
    dirty = run_pin(expected)
    assert clean.returncode == 0
    assert wrong.returncode != 0 and "Expected checkout" in wrong.stderr
    assert status.startswith(" M")
    print(f"BUILD_PIN_CONTROL clean_exit={clean.returncode} wrong_head_exit={wrong.returncode}")
    print(f"BUILD_PIN_CHALLENGE tracked_wrapper_change={status.strip()} dirty_exit={dirty.returncode}")
    assert dirty.returncode == 1 and "Dependency checkout must be clean" in dirty.stderr
