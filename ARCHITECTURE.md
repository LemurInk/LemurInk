# Architecture and ownership

The project retains CrossPoint's source tree and Git ancestry. [The device catalog](config/devices.json) maps commands, CI targets, verification states, display dimensions and website routes. Release metadata joins the catalog by device ID. Firmware flags remain in [platformio.ini](platformio.ini). FreeInk profiles and HAL definitions are authoritative for hardware.

| Boundary | Owner |
| --- | --- |
| Physical I/O and storage | lib/hal and the pinned freeink-sdk |
| EPUB parsing, fonts and rendering | lib/Epub, lib/EpdFont, lib/GfxRenderer and the SDK |
| UI and navigation | src/activities, src/components and the upstream activity manager |
| Networking, SD installation and recovery | src/network and src/activities/settings |
| Identity | src/PocketInk.h, STR_POCKETINK, the platformio.ini version and the shared book mark |
| Desktop | simulator/macos.ini, simulator/compat.py and scripts/pocket.py |
| Packaging, USB and web installation | scripts/firmware.py, scripts/usb.py, website/src/flash.ts and website/src/installer.ts |

The open book mark uses fixed-size renderer strokes with a bookmark cutout. Its monochrome SVG is also the local web UI icon and website favicon. The About version string doubles as the packaging identity. Keep its format under test. The existing USB descriptors, plugin API, cache directories and sync server names retain their upstream identifiers.

The six SDL environments extend the official macOS sample. A pre-build hook patches only the environment's downloaded simulator files. It supplies unscaled layout, X3 dimensions, the glass-frame no-op and a failed calibration result. It allows SDL to choose software rendering for headless tests. The S31-only source is excluded. No new physical driver, rendering engine or storage format is introduced.

## Update boundary

Upstream queried the latest CrossPoint GitHub release. PocketInk removes that settings action and returns NO_UPDATE before any network request. Manual SD and boot recovery code remain upstream. The static firmware/ota.json contains stable and beta metadata with enabled set to false. The on-device client does not consume it yet.

Enabling network installation requires device-specific release selection, semantic version and downgrade checks, authenticated HTTPS metadata, a verified image digest and board tag, inactive-slot write and verified boot rollback on each physical revision. Do not enable unattended updates. The web installer and USB tool have a narrower app0-only policy described in [FLASHING.md](FLASHING.md).
