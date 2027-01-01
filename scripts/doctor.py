import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import re

errors = []
if not Path(".venv/bin/python").is_file():
    errors.append("Missing project Python environment")
for tool in ("astro", "playwright"):
    if not Path("website/node_modules/.bin", tool).is_file():
        errors.append("Missing local website tool " + tool)
nested = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio")) / "penv/bin/pio"

versions = {
    "git": r"git version 2\.", "cmake": r"version [34]\.", "clang++": r"clang version (1[6-9]|[2-9]\d)",
    "sdl2-config": r"^2\.", "node": r"^v(2[4-9]|[3-9]\d)\.", "pnpm": r"^12\.31\.0$",
    "pio": r"version 6\.1\.19$", "esptool": r"5\.7\.0", "python3": r"3\.13\.",
}
if nested.is_file():
    versions[str(nested)] = versions["pio"]
for command, expected in versions.items():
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
if shutil.which("git"):
    sdk = subprocess.run(["git", "submodule", "status", "--recursive"], text=True, capture_output=True)
    if sdk.returncode or not sdk.stdout or any(line.startswith(("-", "+", "U")) for line in sdk.stdout.splitlines()):
        errors.append("Cannot verify the pinned SDK checkout")
if errors:
    sys.exit("\n".join(errors) + "\nSee DEVELOPMENT.md and run make setup")
