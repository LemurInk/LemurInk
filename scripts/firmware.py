"""Validate PlatformIO output and package LemurInk releases."""
import configparser
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
from datetime import datetime, timezone

from esptool.bin_image import LoadFirmwareImage
from pocket import CATALOG, DEVICES

APP = 0x10000
LIMIT = 0x640000
# From the pinned platform's boot_app0.bin and partitions.csv.
SELECTOR = "f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0"
TABLE = "bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce"
CHIPS = {"ESP32-S3": 9, "ESP32-C3": 5}
TAG = re.compile(r"v((?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*))(?:-(beta|nightly)\.([1-9]\d*))?")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def checked_app(data, chip, board):
    require(len(data) > 32 and data[0] == 0xE9, "Invalid app header")
    require(int.from_bytes(data[12:14], "little") == CHIPS[chip], "Wrong MCU")
    image = LoadFirmwareImage(chip.lower().replace("-", ""), data)
    length = image.data_length + 32
    require(length <= min(LIMIT, len(data)) and image.calculate_checksum() == image.checksum
            and image.append_digest and image.stored_digest == image.calc_digest, "Damaged ESP image")
    require(re.findall(rb"CROSSPOINT-BOARD-V1:([^;]{1,23});", data[:length]) == [board.encode()], "Wrong board")
    return length


def verify_image(data, d, version):
    require(checked_app(data, d["chip"], d["board"]) == len(data), "Unexpected trailing bytes")
    require(b"Lemur.ink " + version.encode() + b"\0" in data, "Wrong Lemur.ink version")


def check_layout(layout):
    require(layout["offset"] == APP and layout["capacity"] == LIMIT and layout["table"] == TABLE
            and layout["selector"] == SELECTOR and re.fullmatch("[0-9a-f]{64}", layout["boot"]),
            "Unverified boot, partition table or OTA selector")


def check_factory(factory, data, layout):
    require(len(factory) == APP + len(data) and factory[APP:] == data,
            "Factory image differs from application")
    require(sha(factory[:0x8000]) == layout["boot"] and sha(factory[0x8000:0x8c00]) == layout["table"]
            and sha(factory[0xe000:APP]) == layout["selector"], "Factory image has an unsupported layout")


def approved(d, tag=None):
    eligible = all(d[field] is True for field in ("hardware", "build", "simulated"))
    if tag is None:
        return eligible
    return all(d[field] is True for field in ("build", "simulated")) and (
        eligible or d.get("approvedRelease") == tag
    )


def inspect(d, env, version=None):
    root = Path(".pio/build") / env
    data = (root / "firmware.bin").read_bytes()
    if not version:
        match = re.search(rb"Lemur\.ink ([0-9.]+-dev-[^\0]+)\0", data)
        require(match, "Missing development version")
        version = match[1].decode()
    verify_image(data, d, version)
    table = (root / "partitions.bin").read_bytes()
    factory = (root / "firmware.factory.bin").read_bytes()
    require(len(table) == 3072 and factory[0x8000:0x8c00] == table and factory[APP:] == data,
            "Factory image differs from app or partition table")
    require(struct.unpack_from("<HBBII", table, 32) == (0x50AA, 1, 0, 0xe000, 8192) and
            struct.unpack_from("<HBBII", table, 64) == (0x50AA, 0, 16, APP, LIMIT),
            "Unsupported OTA selector or app0 layout")
    layout = {"offset": APP, "capacity": LIMIT, "table": sha(table), "boot": sha(factory[:0x8000]),
              "selector": sha(factory[0xe000:APP])}
    check_layout(layout)
    check_factory(factory, data, layout)
    return data, dict(device=d["id"], board=d["board"], chip=d["chip"], version=version,
                      layout=layout, size=len(data), sha256=sha(data))


def package(d, env, dest, tag=None):
    data, meta = inspect(d, env, tag[1:] if tag else None)
    channel = (TAG.fullmatch(tag)[2] or "stable") if tag else "development"
    label = re.sub(r"[^a-zA-Z0-9_.-]", "-", meta["version"])
    name = f"lemurink-v{label}-{d['id']}"
    require(re.fullmatch(r"[a-zA-Z0-9_.-]+", name), "Unsafe artifact name")
    meta.update(channel=channel, binary=name + ".bin", manifest=name + ".json",
                built=datetime.now(timezone.utc).isoformat(),
                commit=subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip(),
                upstream=CATALOG["upstream"], compatibility=d["notes"], requirements=CATALOG["requirements"])
    dest.mkdir(exist_ok=True, parents=True)
    (dest / meta["binary"]).write_bytes(data)
    if d["key"] == "eego":
        meta["factory"] = name + "-factory.bin"
        (dest / meta["factory"]).write_bytes((Path(".pio/build") / env / "firmware.factory.bin").read_bytes())
    (dest / meta["manifest"]).write_text(json.dumps(meta, indent=2) + "\n")
    (dest / (name + ".sha256")).write_text(meta["sha256"] + "  " + meta["binary"] + "\n")
    print(meta["binary"], meta["sha256"])


def index(root, private_trial=False):
    entries = []
    ota_entries = []
    public_ota = False
    for path in sorted(root.glob("lemurink-*.json")):
        m = json.loads(path.read_text())
        d = next(d for d in DEVICES.values() if d["id"] == m["device"])
        tag = "v" + m["version"]
        match = TAG.fullmatch(tag)
        eligible = approved(d, tag) or (private_trial and d["key"] == "eego" and m["channel"] == "stable")
        require(match and (match[2] or "stable") == m["channel"] and eligible, "Unapproved release")
        private_entry = private_trial and d["key"] == "eego" and m["channel"] == "stable"
        public_entry = m["channel"] == "stable" and d.get("publicOtaRelease") == tag
        public_ota = public_ota or public_entry
        name = f"lemurink-{tag}-{d['id']}"
        require(path.name == m["manifest"] == name + ".json" and m["binary"] == name + ".bin"
                and m["chip"] == d["chip"] and m["board"] == d["board"], "Manifest mismatch")
        data = (root / m["binary"]).read_bytes()
        verify_image(data, d, m["version"])
        require(sha(data) == m["sha256"] and len(data) == m["size"], "Bad digest or size")
        check_layout(m["layout"])
        if "factory" in m:
            require(m["factory"] == name + "-factory.bin", "Unsafe factory artifact name")
            check_factory((root / m["factory"]).read_bytes(), data, m["layout"])
        entries.append(m)
        if private_entry or public_entry:
            ota_entry = m
            if d["key"] == "eego" and tuple(map(int, match[1].split("."))) >= (0, 1, 2):
                # v0.1.1 accepts only pocketink-v; keep the alias so its
                # latest-release updates remain usable. v0.1.2+ accepts both.
                legacy = f"pocketink-{tag}-{d['id']}.bin"
                (root / legacy).write_bytes(data)
                ota_entry = dict(m, binary=legacy)
            ota_entries.append(ota_entry)
    require({p.name for p in root.glob("*.bin")} ==
            {asset for m in entries for asset in (m["binary"], m.get("factory")) if asset} |
            {m["binary"] for m in ota_entries}, "Orphan firmware binary")
    root.mkdir(exist_ok=True, parents=True)
    entries.sort(key=lambda m: list(map(int, re.findall(r"\d+", m["version"]))), reverse=True)
    ota_entries.sort(key=lambda m: list(map(int, re.findall(r"\d+", m["version"]))), reverse=True)
    (root / "catalog.json").write_text(json.dumps(entries, indent=2) + "\n")
    channels = ("stable",) if private_trial else ("stable", "beta")
    ota_enabled = private_trial or public_ota
    ota_releases = ota_entries if ota_enabled else [m for m in entries if m["channel"] in channels]
    (root / "ota.json").write_text(json.dumps({"enabled": ota_enabled, "releases": ota_releases}, indent=2) + "\n")


def private_trial(tag):
    match = TAG.fullmatch(tag)
    require(match and not match[2], "Private OTA trial requires a stable vX.Y.Z tag")
    dest = Path(".artifacts/ota-trial") / tag
    require(not dest.exists(), "Trial directory already exists")
    package(DEVICES["eego"], "eego_a4-gh_release", dest, tag)
    index(dest, private_trial=True)
    print(f"Private A4 OTA trial: {dest}; do not publish this directory")


def release(tag):
    match = TAG.fullmatch(tag)
    require(match, "Use vX.Y.Z, vX.Y.Z-beta.N or vX.Y.Z-nightly.N")
    selected = [d for d in DEVICES.values() if approved(d, tag)]
    require(selected, "No hardware-verified profiles")
    ini = Path("platformio.ini")
    config = configparser.ConfigParser()
    config.read(ini)
    require(config["crosspoint"]["version"] == match[1], "Tag does not match project version")
    original = ini.read_text()
    dest = Path(".artifacts/release") / tag
    dest.mkdir(parents=True, exist_ok=False)
    with tempfile.NamedTemporaryFile(mode="w", suffix=".ini", dir=".artifacts") as temp:
        temp.write(original.replace("version = " + match[1], "version = " + tag[1:], 1))
        temp.flush()
        for env in dict.fromkeys(d["env"] for d in selected):
            target = "gh_release" if env == "default" else env + "-gh_release"
            if env == "eego_a4":
                target = "eego_a4-public_release"
            subprocess.run(["pio", "run", "--project-conf", temp.name, "-e", target], check=True)
            subprocess.run([sys.executable, "scripts/build_release_license.py", "--env", target,
                            "--repository", "LemurInk/LemurInk", "--output", dest / f"LICENSE-{env}.txt"], check=True)
            for d in selected:
                if d["env"] == env:
                    package(d, target, dest, tag)
        index(dest)


if __name__ == "__main__":
    action, arg = sys.argv[1:]
    if action == "release":
        release(arg)
    elif action == "index":
        index(Path(arg))
    elif action == "verify":
        devices = [d for d in DEVICES.values() if d["env"] == arg]
        require(devices, "Unknown build environment")
        for device in devices:
            package(device, arg, Path(".artifacts/development"))
    elif action == "private-trial":
        private_trial(arg)
    else:
        sys.exit("Use verify ENV, index DIRECTORY, private-trial TAG or release TAG")
