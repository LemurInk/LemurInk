# PocketInk implementation status

Local macOS arm64 verification on 2027-01-01. The development artifacts use source commit 7bb430a6 plus the reviewed working-tree OTA change. Later changes cover diagnostics, CI, tests, documentation, web layout and private A4 OTA. The owner reports that a locally built image installs and boots on the frontlit A4; network update and rollback still require physical evidence.

| Reader | Environment | Firmware | SDL | Physical | App bytes | SHA-256 prefix |
| --- | --- | --- | --- | --- | ---: | --- |
| EEGOREAD A4 | `eego_a4` | Build verified | Simulator verified | Experimental | 5,561,728 | `63c898649efe` |
| EEGOREAD A4 Lite | `eego_a4` | Build verified | Simulator verified | Experimental | 5,561,728 | `63c898649efe` |
| Metalio E-Ink 4 | `metalio_eink4` | Build verified | Simulator verified | Experimental | 5,531,392 | `5c9d7c93e2f0` |
| Xteink X3 | `default` | Build verified | Simulator verified | Experimental | 5,613,616 | `cbc5c11f3ac0` |
| Xteink X4 | `default` | Build verified | Simulator verified | Experimental | 5,613,616 | `cbc5c11f3ac0` |
| Xteink X4 Pro | `x4pro` | Build verified | Simulator verified | Experimental | 5,557,456 | `5c2fb1536150` |

The lightless A4 profile is the upstream model for the proposed Lite target. Exact retail equivalence remains unverified. X3 and X4 share the C3 runtime detection path. Other upstream device configurations are outside PocketInk's verified set. See [the catalog](config/devices.json) for panels, capabilities, notes and machine-readable flags.

## Evidence

- Native ARM64 SDL window, A4 story opening, page gesture, settings, failed hotspot, sleep and wake. Other profiles cover boot, home and file navigation. BMP capture works. Regression evidence includes screen text, grayscale PNGs and two page hashes.
- Four PlatformIO development builds. Each profile has a separate manifest, app-only BIN and SHA-256 file under .artifacts/development. The assembly check uses the generated factory reference for each environment. These are development artifacts.
- 1,464 native tests and eleven Python checks pass for the private OTA change. Website source, browser tests and the browser installer are maintained outside this firmware repository.
- A4 cppcheck reports no defects. Hosted Actions have run; the latest develop firmware matrix passed, while the native job failed or was cancelled around the runner's missing Cairo dependency. The native simulator also emits upstream compiler warnings. Both the project and user-level PlatformIO Python environments on this Mac use pioarduino 6.1.19.
- The pinned simulator predates some firmware HAL methods. [Architecture](ARCHITECTURE.md) records the local compatibility changes. Builds through Make serialize generation of board-dependent translation files. After rebuilding from an empty cache, the A4 settings check passed again following all other profile builds. Earlier cached objects and development images remain outside the active build in .artifacts/precheck.

## Remaining gates

The installer blocks all public writes because no device has completed physical verification. The local USB commands still require real hardware acceptance, including a verified boot path, backup and recovery. No authorized release exists to verify public distribution. Public OTA stays disabled. The private A4 development client and its local HTTPS trial are implemented, but update, interruption and rollback evidence remains with the owner. The catalog is empty until approval. Review the [upstream licensing questions](licenses/README.md) before distribution.

The public GitHub repository contains PocketInk main and develop with hosted Actions. The tag ruleset and `firmware-release` approval environment are configured. There has been no GitHub Release, DNS change or Pages deployment from this OTA work. Use [the release gates](RELEASING.md) and [domain instructions](DOMAIN_SETUP.md) only after approval.
