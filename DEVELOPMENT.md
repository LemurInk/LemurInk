# Local development

Use native macOS arm64 with the Xcode command line tools. Install missing host tools with Homebrew. Check existing versions before installing.

```sh
xcode-select -p
brew install git python@3.13 sdl2 cmake node
npm install -g pnpm@12.31.0
make setup
make doctor
```

Use Node 24 or 26. The verified machine used Node 26, Python 3.13 and SDL 2.32. The make targets prepend the project's .venv to PATH. For direct commands use `source .venv/bin/activate`. PlatformIO uses pioarduino 6.1.19, platform 55.03.311 and a persistent .cache. The platform may set up its own nested Python environment when fetching tools. For the C3 custom core, check that its pio version matches the outer one. If it differs, use an isolated build account or review the effect on other projects before running `python -m pip --python ~/.platformio/penv/bin/python install pioarduino==6.1.19`.

Open [PocketInk.code-workspace](PocketInk.code-workspace) in VS Code. Use **Terminal → Run Task** for each simulator build and launch. The recommended extensions cover PlatformIO, Python, C++, Astro and Playwright. A bare upstream PlatformIO build selects C3. Use Make for the PocketInk A4 default.

| Profile | Native simulator | Firmware |
| --- | --- | --- |
| EEGOREAD A4 | `make sim` or `make sim-eego` | `make build` or `make build-eego` |
| A4 without light | `make sim-eego-lite` | `make build-eego-lite` |
| Metalio E-Ink 4 | `make sim-metalio` | `make build-metalio` |
| Xteink X3 | `make sim-x3` | `make build-x3` |
| Xteink X4 | `make sim-x4` | `make build-x4` |
| Xteink X4 Pro | `make sim-x4-pro` | `make build-x4-pro` |

Use `make sim-build-eego` to compile without launching. Substitute any key from [the catalog](config/devices.json). The build lock serializes translation generation. Avoid concurrent raw PlatformIO invocations in the same checkout.

## Simulator

Each key gets a working directory under .state and its own fs_ virtual SD card. The first launch seeds an original story from [story.py](scripts/story.py) and a CrossPoint table test. Put your own EPUBs there. Use the mouse for taps and swipes on touch profiles. A4 has Up, Down and P for power. H models the touch screen key. Use arrows, Enter and Escape on X4. Metalio has different key mappings. See the [pinned controls](https://github.com/crosspoint-reader/crosspoint-simulator/blob/841f1db957b4210a9807fb6f4d8fdaef4fd499e5/README.md).

```sh
CROSSPOINT_SIM_SCREEN_TEXT=1 CROSSPOINT_SIM_HTTP_LOG=requests.jsonl \
CROSSPOINT_SIM_INPUT_SCRIPT='900:SHOT:screen.bmp;1300:QUIT' make sim
```

Output paths in that command are relative to .state/eego. Network calls can reach real hosts. Keep credentials and logs private. Use CROSSPOINT_SIM_HTTP_ROUTES with a local route fixture or CROSSPOINT_SIM_WIFI_AP=fail for offline tests. SDL models frontlight state. It cannot measure voltage, panel timing, ghosting or actual brightness.

## Website

Run `make website` and open the URL printed by Astro, normally http://127.0.0.1:4321/. Use `make website-build` for website/dist. Preview a project path with `PAGES_BASE=/PocketInk/ make website-build` and serve that directory at /PocketInk/. Run a normal build again before apex deployment.

`make clean` removes only generated .pio/build, build/test and website/dist. State, backups, package downloads and build caches remain. Never use a broad ignored-file cleanup in this checkout.
