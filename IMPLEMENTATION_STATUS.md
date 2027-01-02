# PocketInk implementation status

Local macOS arm64 verification on 2027-01-02. The historical development artifacts listed below use source commit 38cab7ad plus the reviewed release-metadata change; the other profile artifacts use 7bb430a6. The reviewed v0.1.1 candidate adds typography, Literata, sleep-screen and scoped public-OTA changes with fresh host builds. The owner reports a successful v0.1.0 private HTTPS update and a controlled rollback on the frontlit A4.

| Reader | Environment | Firmware | SDL | Physical | App bytes | SHA-256 prefix |
| --- | --- | --- | --- | --- | ---: | --- |
| EEGOREAD A4 | `eego_a4` | Build verified | Simulator verified | Owner verified OTA and rollback | 5,561,728 | `15024d28ff5b` |
| EEGOREAD A4 Lite | `eego_a4` | Build verified | Simulator verified | Experimental | 5,561,728 | `15024d28ff5b` |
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

Only the frontlit A4 has owner-reported v0.1.0 OTA and rollback verification and the owner's scoped `v0.1.1` approval. Every other profile remains unverified. The current candidate's full bench checklist is not claimed complete, and the [upstream licensing questions](licenses/README.md) remain disclosed with the release notices. Public OTA is enabled only for the stable frontlit A4 `v0.1.1` entry through the version-scoped `approvedRelease` and `publicOtaRelease` exceptions.

The public GitHub repository contains PocketInk main and develop with hosted Actions. The tag ruleset and `firmware-release` approval environment are configured. PocketInk v0.1.0 was the first GitHub Release; v0.1.1 adds the scoped public A4 manifest. Website DNS and Pages deployment remain separate. Use [the release gates](RELEASING.md) and [domain instructions](DOMAIN_SETUP.md) only after approval.
