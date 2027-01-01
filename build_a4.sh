#!/bin/sh
set -eu
cd "$(dirname "$0")"

if [ ! -x .venv/bin/python ]; then
    echo "Run make setup in the PocketInk directory first." >&2
    exit 1
fi

make build-eego
PYTHONPATH=scripts .venv/bin/python - <<'PY'
import json
from pathlib import Path
from firmware import inspect
from pocket import DEVICES

device = DEVICES["eego"]
data, meta = inspect(device, device["env"])
binary = Path("build/PocketInk-A4.bin")
binary.parent.mkdir(exist_ok=True)
binary.write_bytes(data)
binary.with_suffix(".json").write_text(json.dumps(dict(meta, channel="development"), indent=2) + "\n")
print(f"Verified {binary.resolve()} ({len(data)} bytes)\nSHA-256 {meta['sha256']}")
print("See FLASHING.md for the authorized USB installation workflow.")
PY
