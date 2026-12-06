"""Exercise the actual CMake dependency guard using an isolated Git fixture."""
from pathlib import Path
import re
import subprocess
import tempfile

product = Path(__file__).resolve().parents[1]
source = (product / "CMakeLists.txt").read_text(encoding="utf-8")
match = re.search(r"(?ms)^    function\(mda_require_pin directory commit\).*?^    endfunction\(\)", source)
if not match:
    raise RuntimeError("actual pin guard missing")
with tempfile.TemporaryDirectory(prefix="mda-pin-") as directory:
    work = Path(directory)
    repo = work / "dependency"
    repo.mkdir()
    def git(*args):
        return subprocess.check_output(["git", "-C", str(repo), *args], text=True).strip()
    git("init", "-q")
    git("config", "user.name", "MDA fixture")
    git("config", "user.email", "fixture@example.invalid")
    wrapper = repo / "wrapper.cpp"
    wrapper.write_text("// original fixture\n", encoding="utf-8")
    git("add", "wrapper.cpp")
    git("commit", "-qm", "fixture")
    head = git("rev-parse", "HEAD")
    script = work / "pin.cmake"
    def run(pin, accepted, message):
        script.write_text("find_package(Git REQUIRED)\n" + match.group() +
                          '\nmda_require_pin("' + repo.as_posix() + '" ' + pin + ')\n',
                          encoding="utf-8")
        result = subprocess.run(["cmake", "-P", str(script)], capture_output=True, text=True)
        if (result.returncode == 0) != accepted or (message and message not in result.stderr):
            raise RuntimeError(result.stdout + result.stderr)
    run(head, True, "")
    run("0"*40, False, "Expected checkout")
    wrapper.write_text("// modified fixture\n", encoding="utf-8")
    run(head, False, "Dependency checkout must be clean")
    git("add", "wrapper.cpp")
    run(head, False, "Dependency checkout must be clean")
    git("reset", "--hard", "HEAD")
    extra = repo / "untracked.cpp"
    extra.write_text("// untracked\n", encoding="utf-8")
    run(head, False, "Dependency checkout must be clean")
    extra.unlink()
    run(head, True, "")
    print("CODEX_PIN_GUARD clean and restored accepted; wrong HEAD, unstaged, staged, untracked rejected")
