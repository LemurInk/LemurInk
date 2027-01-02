# PocketInk implementation status

Local macOS arm64 verification on 2027-01-02. The historical development artifacts listed below use source commit 38cab7ad plus the reviewed release-metadata change; the other profile artifacts use 7bb430a6. The reviewed v0.1.3 candidate adds Firmware-screen OTA, a Literata-only A4 book font, a smoother sleep numeral and a curated static font catalog with fresh host builds. The owner reports a successful v0.1.0 private HTTPS update and a controlled rollback on the frontlit A4.

The v0.1.5 release candidate adds page-aware chapter titles in the reader status bar and toolbar and wolfSSL SHA-384 support for GitHub's ECDSA-SHA384 certificate chain, alongside version-scoped public OTA metadata for A4. The owner approved this release and public OTA on 2027-01-02. Public OTA on the physical candidate is not yet verified; pre-v0.1.5 firmware lacks SHA-384 and needs one local SD or USB install to reach v0.1.5.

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
- 1,465 native tests and the full A4/X4 Atelier UI suite pass for v0.1.3. Website type checking, static build and 22 browser tests pass; two optional factory-fixture tests skip. All 46 curated font links answer HTTP 200 and eight sampled assets match their recorded CRC32. Website source, browser tests and the browser installer are maintained outside this firmware repository.
- A4 cppcheck reports no defects. Hosted Actions have run; the latest develop firmware matrix passed, while the native job failed or was cancelled around the runner's missing Cairo dependency. The native simulator also emits upstream compiler warnings. Both the project and user-level PlatformIO Python environments on this Mac use pioarduino 6.1.19.
- The pinned simulator predates some firmware HAL methods. [Architecture](ARCHITECTURE.md) records the local compatibility changes. Builds through Make serialize generation of board-dependent translation files. After rebuilding from an empty cache, the A4 settings check passed again following all other profile builds. Earlier cached objects and development images remain outside the active build in .artifacts/precheck.

## Remaining gates

Only the frontlit A4 has owner-reported v0.1.0 OTA and rollback verification. It also has the owner's scoped `v0.1.5` release and public OTA approval. Every other profile remains unverified, and live public OTA on the v0.1.5 candidate is not yet verified on hardware. The current candidate's full bench checklist is not claimed complete, and the [upstream licensing questions](licenses/README.md) remain disclosed with the release notices. Public OTA is enabled only for the stable frontlit A4 `v0.1.5` entry through the version-scoped `approvedRelease` and `publicOtaRelease` exceptions.

The public GitHub repository contains PocketInk main and develop with hosted Actions. The tag ruleset and `firmware-release` approval environment are configured. PocketInk v0.1.0 was the first GitHub Release; v0.1.3 added the Firmware-screen update action, Literata-only A4 book font, smoother sleep numeral and static font catalog. v0.1.5 syncs the reader chapter title with the current page and fixes OTA TLS for GitHub ECDSA-SHA384 certificates with public OTA enabled for the scoped A4 entry. The website reads `catalog.json` from the latest GitHub release; DNS and Pages deployment remain separate. Use [the release gates](RELEASING.md) and [domain instructions](DOMAIN_SETUP.md) only after approval.
