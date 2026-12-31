"""Exercise the actual SDL input path with isolated cards and saved screen evidence."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image
from pocket import DEVICES, prepare

out = Path(".artifacts/ui").resolve()
out.mkdir(parents=True, exist_ok=True)


def run(key, name, actions, expected, shots, **extra):
    d = DEVICES[key]
    exe = Path(".pio/build", d["sim"], "program").resolve()
    folder = out / name
    folder.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as work:
        card = Path(work) / "fs_"
        prepare(card)
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", CROSSPOINT_SIM_SCREEN_TEXT="1",
                   CROSSPOINT_SIM_SD=str(card), CROSSPOINT_SIM_INPUT_SCRIPT=actions,
                   CROSSPOINT_SIM_WAIT_TIMEOUT_MS="5000", **extra)
        with (folder / "serial.log").open("w") as log:
            subprocess.run([exe], cwd=work, env=env, timeout=22, stdout=log,
                           stderr=subprocess.STDOUT, check=True)
        text = (folder / "serial.log").read_text()
        for word in ["SCREEN: PocketInk | BOOTING", "Entering activity: Home", *expected]:
            assert word in text, (name, word)
        digests = []
        for shot in shots:
            im = Image.open(Path(work) / (shot + ".bmp")).convert("L")
            assert im.size == tuple(reversed(d["resolution"])), (key, im.size)
            assert im.getextrema() == (0, 255), shot
            im.save(folder / (shot + ".png"))
            digests.append(hashlib.sha256(im.tobytes()).hexdigest())
        assert len(set(digests)) == len(shots)
        print(name, "PASS", *shots)
        return digests


if __name__ == "__main__":
    for key in sys.argv[1:] or ["eego"]:
        touch = "Touch" in DEVICES[key]["capabilities"]
        action = "TAP:0.35,0.45" if touch else "ENTER"
        run(key, key, f"400:SHOT:home.bmp;650:{action};1150:SHOT:library.bmp;1400:QUIT",
            ["Entering activity: FileBrowser", "SD card", "Night Train"], ["home", "library"])
        if key != "eego":
            continue
        hashes = run(key, "read", "500:TAP:200,345;1000:TAP:200,121;1650:SHOT:first.bmp;"
                     "1900:SWIPE:450,310,80,310,190;2700:SHOT:second.bmp;3000:QUIT",
                     ["Entering activity: EpubReader", "Mara", "Three | flashes"], ["first", "second"])
        baseline = Path("tests/a4.sha256")
        if baseline.exists():
            assert hashes == baseline.read_text().split(), "Review .artifacts/ui/read before updating baseline"
        print("Page hashes", *hashes)
        run(key, "settings", "600:TAP:200,560;1100:SHOT:settings.bmp;1300:QUIT",
            ["Entering activity: SettingsList", "Controls | Library | Connectivity"], ["settings"])
        run(key, "offline", "520:TAP:200,490;1050:TAP:200,300;1950:SHOT:home.bmp;2300:QUIT",
            ["Failed to start Access Point!"], ["home"], CROSSPOINT_SIM_WIFI_AP="fail")
        run(key, "power", "700:SLEEP;3400:UP;5400:QUIT",
            ["PocketInk | SLEEPING", "wake.bmp"], ["wake"],
            CROSSPOINT_SIM_INPUT_SCRIPT_AFTER_WAKE="900:SHOT:wake.bmp;1300:QUIT")
