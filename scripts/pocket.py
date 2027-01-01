"""Catalog-backed build and simulator entry points. Run from the repository root."""
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

CATALOG = json.loads(Path("config/devices.json").read_text())
DEVICES = {d["key"]: d for d in CATALOG["devices"]}
ENVS = list(dict.fromkeys(d["env"] for d in DEVICES.values()))


def prepare(card):
    card.mkdir(parents=True, exist_ok=True)
    from story import story
    if not (card / "Night Train.epub").exists():
        story(card / "Night Train.epub")
    name = "test_tables.epub"
    if not (card / name).exists():
        shutil.copyfile(Path("test/epubs") / name, card / name)


def build(env):
    # PlatformIO generates board-dependent translation tables in the shared source tree.
    Path(".pio").mkdir(exist_ok=True)
    with Path(".pio/pocketink.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        subprocess.run(["pio", "run", "-e", env], check=True)


if __name__ == "__main__":
    action = sys.argv[1]
    if action == "matrix":
        print(json.dumps(ENVS))
    elif action == "build-all":
        for env in ENVS:
            build(env)
    elif action == "upstream-check":
        base = CATALOG["upstream"]
        subprocess.run(["git", "fetch", "--no-tags", "upstream", "develop"], check=True)
        for args in (["rev-list", "--left-right", "--count", base + "...FETCH_HEAD"],
                     ["log", "--oneline", "-25", base + "..FETCH_HEAD"],
                     ["ls-remote", "--tags", "--sort=-version:refname", "--refs", "upstream"]):
            result = subprocess.check_output(["git", *args], text=True)
            print("\n".join(result.splitlines()[:25]))
    else:
        key = sys.argv[2]
        if key not in DEVICES:
            sys.exit(f"Unknown profile {key}. Choose from {', '.join(DEVICES)}")
        d = DEVICES[key]
        if action == "build":
            build(d["env"])
        elif action in ("sim", "sim-build"):
            build(d["sim"])
            if action == "sim":
                root = Path(".state") / key
                prepare(root / "fs_")
                exe = Path(".pio/build", d["sim"], "program").resolve()
                os.chdir(root)
                os.environ["CROSSPOINT_SIM_SD"] = str(Path("fs_").resolve())
                os.execv(exe, [str(exe)])
        else:
            sys.exit("Unknown command")
