#!/bin/sh
set -eu
cd "$(dirname "$(realpath "$0")")"

if [ ! -x .venv/bin/python ]; then
    echo "Brakuje środowiska PocketInk. Uruchom make setup w katalogu $PWD." >&2
    exit 1
fi

# Start each demo with a fresh Polish card and synthetic books.
PYTHONPATH=scripts:tests exec .venv/bin/python - <<'PY'
import os
from pathlib import Path
import subprocess
import tempfile

from atelier_books import books, RIVER
from pocket import DEVICES

exe = Path(".pio/build", DEVICES["eego"]["sim"], "program").resolve()
if not os.access(exe, os.X_OK):
    subprocess.run(["make", "sim-build-eego"], check=True)
with tempfile.TemporaryDirectory(prefix="atelier-trial-") as work:
    card = Path(work) / "fs_"
    cache = card / ".crosspoint"
    cache.mkdir(parents=True)
    (cache / "settings.json").write_text('{"language":"PL","clockShowHeader":1}')
    books(card, RIVER)
    routes = Path(work) / "routes.json"
    routes.write_text('{"unmatched":"fail","routes":[]}')
    env = dict(os.environ, CROSSPOINT_SIM_SD=str(card), CROSSPOINT_SIM_HTTP_ROUTES=str(routes),
               CROSSPOINT_SIM_HTTP_LOG=str(Path(work) / "http.jsonl"))
    subprocess.run([exe], cwd=work, env=env, check=True)
PY
