"""One USB session for discovery, readback, backup and an explicitly authorized app write."""
from datetime import datetime, timezone
import os
from pathlib import Path
import subprocess
import sys

import esptool
from serial.tools import list_ports

from firmware import APP, CHIPS, LIMIT, checked_app, inspect, require, sha
from pocket import DEVICES

SIZE = 16 * 1024 * 1024


def check_security(rom, device):
    require(rom.CHIP_NAME == device["chip"] and not rom.secure_download_mode,
            "Unexpected chip or restricted download mode")
    info = rom.get_security_info()
    require(info["chip_id"] == CHIPS[device["chip"]] and info["flags"] == 0
            and info["flash_crypt_cnt"] == 0 and not rom.get_secure_boot_enabled()
            and not rom.get_flash_encryption_enabled(), "Protected or unknown device. Stop here.")


def compatible(dump, manifest):
    layout = manifest["layout"]
    require(len(dump) == SIZE and sha(dump[:0x8000]) == layout["boot"]
            and sha(dump[0x8000:0x8c00]) == layout["table"]
            and sha(dump[0xe000:APP]) == layout["selector"],
            "Bootloader, partitions or active slot differ. Keep the backup and stop.")
    checked_app(dump[APP:APP + LIMIT], manifest["chip"], manifest["board"])


def backup(esp):
    os.umask(0o077)
    root = Path("backups") / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    root.mkdir(mode=0o700, parents=True, exist_ok=False)
    data = esptool.read_flash(esp, 0, SIZE)
    require(data and len(data) == SIZE and data == esptool.read_flash(esp, 0, SIZE),
            "Flash readbacks differ. Backup rejected.")
    path = root / "flash.bin"
    path.write_bytes(data)
    require(path.read_bytes() == data, "Backup verification failed")
    (root / "flash.sha256").write_text(sha(data) + "  flash.bin\n")
    print("Verified private backup", path, sha(data))
    return data


def main(action):
    ports = {p.device: p.description for p in list_ports.comports() if p.vid is not None}
    for path, description in ports.items():
        print(path, description)
    port = os.getenv("PORT")
    require(port in ports, "Set PORT to a listed USB serial device. No port is selected automatically.")
    if action == "monitor":
        subprocess.run(["pio", "device", "monitor", "--port", port, "--baud", "115200"], check=True)
        return
    require(action in ("backup", "flash-eego"), "Unknown action")
    writing = action == "flash-eego"
    device = DEVICES["eego" if writing else os.getenv("DEVICE", "eego")]
    if writing:
        data, manifest = inspect(device, device["env"])
        print(device["model"], device["variant"], manifest)
    rom = esptool.detect_chip(port)
    try:
        check_security(rom, device)
        print(rom.get_chip_description(), "Chip identification alone cannot verify the reader model.")
        esp = rom.run_stub()
        esptool.attach_flash(esp)
        require(esptool.detect_flash_size(esp) == "16MB", "Unknown flash geometry")
        dump = backup(esp)
        if writing:
            compatible(dump, manifest)
            phrase = "WRITE EEGOREAD A4 " + manifest["sha256"][:12]
            require(sys.stdin.isatty() and input(f"Check the model label. Type {phrase} to overwrite app0: ") == phrase,
                    "Write cancelled")
            require(esptool.read_flash(esp, 0, APP) == dump[:APP], "Device state changed")
            esptool.write_flash(esp, [(APP, data)], erase_all=False)
            require(esptool.read_flash(esp, APP, len(data)) == data, "Verification failed. See RECOVERY.md")
            print("Verified app readback. Restart manually and check About.")
    finally:
        rom._port.close()


if __name__ == "__main__":
    try:
        main(sys.argv[1])
    except (ValueError, KeyError, OSError, esptool.FatalError) as exc:
        sys.exit(f"USB stopped: {exc}. See RECOVERY.md before retrying.")
