# PocketInk implementation status

Local macOS arm64 verification on 2026-12-31. The development artifacts use source commit 0ab19dc4. Later changes cover diagnostics, CI, tests, documentation and web layout. No reader has been flashed.

| Reader | Environment | Firmware | SDL | Physical | App bytes | SHA-256 prefix |
| --- | --- | --- | --- | --- | ---: | --- |
| EEGOREAD A4 | `eego_a4` | Build verified | Simulator verified | Experimental | 5,290,272 | `f65193ccc693` |
| EEGOREAD A4 Lite | `eego_a4` | Build verified | Simulator verified | Experimental | 5,290,272 | `f65193ccc693` |
| Metalio E-Ink 4 | `metalio_eink4` | Build verified | Simulator verified | Experimental | 5,275,472 | `82c3b84da016` |
| Xteink X3 | `default` | Build verified | Simulator verified | Experimental | 5,362,432 | `d80dc06de465` |
| Xteink X4 | `default` | Build verified | Simulator verified | Experimental | 5,362,432 | `d80dc06de465` |
| Xteink X4 Pro | `x4pro` | Build verified | Simulator verified | Experimental | 5,301,568 | `1bc8857669b7` |

The lightless A4 profile is the upstream model for the proposed Lite target. Exact retail equivalence remains unverified. X3 and X4 share the C3 runtime detection path. Other upstream device configurations are outside PocketInk's verified set. See [the catalog](config/devices.json) for panels, capabilities, notes and machine-readable flags.

## Evidence

- Native ARM64 SDL window, A4 story opening, page gesture, settings, failed hotspot, sleep and wake. Other profiles cover boot, home and file navigation. BMP capture works. Regression evidence includes screen text, grayscale PNGs and two page hashes.
- Four PlatformIO development builds. Each profile has a separate manifest, app-only BIN and SHA-256 file under .artifacts/development. The assembly check uses the generated factory reference for each environment. These are development artifacts.
- 1,445 native tests, nine Python checks and 13 Firefox tests. Static Astro output has 19 HTML pages. Firefox covers 320, 390, 768, 820, 980, 1024, 1280 and 1440 pixels. The /PocketInk/ preview also passed. The Chrome-only design checker was omitted under the Firefox requirement.
- The A4 cppcheck pass has one low-priority style suggestion to make the disabled update method static. Its interface is retained for compatibility. The native simulator also emits upstream compiler warnings. Actionlint checks workflow syntax. No hosted Actions run has occurred. Both the project and user-level PlatformIO Python environments on this Mac use pioarduino 6.1.19.
- The pinned simulator predates some firmware HAL methods. [Architecture](ARCHITECTURE.md) records the local compatibility changes. Builds through Make serialize generation of board-dependent translation files. After rebuilding from an empty cache, the A4 settings check passed again following all other profile builds. Earlier cached objects and development images remain outside the active build in .artifacts/precheck.

## Remaining gates

The installer blocks all public writes because no device has physical verification. The local USB commands and browser transport still require real hardware acceptance, including a verified boot path, backup and recovery. No authorized release exists to verify public distribution. OTA stays disabled. The catalog is empty until approval. Review the [upstream licensing questions](licenses/README.md) before distribution.

The public GitHub repository was empty when inspected. Local develop contains PocketInk. Local main retains the source baseline for a reviewed fast-forward. There has been no push, GitHub Release, DNS change or Pages deployment. Use [the first push procedure](UPSTREAM_SYNC.md), [release gates](RELEASING.md) and [domain instructions](DOMAIN_SETUP.md) only after approval.
