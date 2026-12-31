import platform
import shutil
import subprocess
import sys
import re

errors = []
for command, expected in {
    "git": r"git version 2\.", "cmake": r"version [34]\.", "clang++": r"clang version (1[6-9]|[2-9]\d)",
    "sdl2-config": r"^2\.", "node": r"^v(2[4-9]|[3-9]\d)\.", "pnpm": r"^12\.31\.0$",
    "pio": r"version 6\.1\.19$", "esptool": r"5\.7\.0", "python3": r"3\.13\.",
}.items():
    args = [command, "version" if command == "esptool" else "--version"]
    if not shutil.which(command):
        errors.append("Missing " + command)
        continue
    output = subprocess.run(args, text=True, capture_output=True)
    version = output.stdout.strip().split("\n")[0]
    print(command, version)
    if output.returncode or not re.search(expected, version):
        errors.append("Check version of " + command)
if platform.system() == "Darwin" and platform.machine() != "arm64":
    errors.append("Use a native Apple Silicon terminal")
if any(line.startswith(("-", "+", "U")) for line in subprocess.check_output(
        ["git", "submodule", "status", "--recursive"], text=True).splitlines()):
    errors.append("SDK checkout differs from the pinned revision")
if errors:
    sys.exit("\n".join(errors) + "\nSee DEVELOPMENT.md and run make setup")
