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

The open book mark uses fixed-size renderer strokes with a bookmark cutout. Its monochrome SVG is also the local web UI icon and website favicon. The Firmware version string doubles as the packaging identity. Keep its format under test. The existing USB descriptors, plugin API, cache directories and sync server names retain their upstream identifiers.

The six SDL environments extend the official macOS sample. A pre-build hook patches only the environment's downloaded simulator files. It supplies unscaled layout, X3 dimensions, the glass-frame no-op and a failed calibration result. It allows SDL to choose software rendering for headless tests. The S31-only source is excluded. No new physical driver, rendering engine or storage format is introduced.

## Update boundary

Upstream queried the latest CrossPoint GitHub release. PocketInk removes that settings action and returns NO_UPDATE before any network request. Manual SD and boot recovery code remain upstream. The static firmware/ota.json contains stable and beta metadata with enabled set to false. The on-device client does not consume it yet.

Enabling network installation requires device-specific release selection, semantic version and downgrade checks, authenticated HTTPS metadata, a verified image digest and board tag, inactive-slot write and verified boot rollback on each physical revision. Do not enable unattended updates. The web installer and USB tool have a narrower app0-only policy described in [FLASHING.md](FLASHING.md).

## Reader screens and upstream merges

The Atelier changes start from PocketInk develop `506af302340ef6c51c6d0d3835dca24a9360d90a`. Compare that revision when rebasing the reader. Lyra owns the shared monochrome drawing functions in `LyraTheme`. Existing activities own navigation, mapped input, screen lifetime and result callbacks. Noto Serif is the default UI font, including small labels and the status bar. The UI bitmaps retain the Noto Sans, Hebrew, Arabic and math symbol fallbacks. Atelier uses separate Noto Serif faces for headings, list titles and cover captions. The reader still uses the selected book font. The Firmware wordmark comes from the full PocketInk SVG rasterized on white at 312 × 80 and packed by `scripts/convert_icon.py`.

Home reads the current recent file. Library resolves only visible records, closes its index before reading progress or cover images and restores the selection by path. The activity manager keeps one in-memory return position. Matching that path can require scanning the index after a reorder. Lyra shares a halftone dot pattern across its decorative bands, splash screens and placeholder covers. The EPUB viewport reserves space for the enabled status and progress strips before pagination so page elements, links, highlights and hit tests agree. Chapter openings use the same text area as subsequent pages. Readers keep the existing 4, 6 and 10 byte progress formats. A staged write is closed and reread before the old file moves to a backup. Reopen recovers the backup if installation of the new record was interrupted. The typography preview owns up to 256 bytes of whole words for one visit. It borrows the title and author from the suspended reader.

The reader and preview apply the saved `textWeight` level in a scoped renderer setting. Level 0 keeps the original raster. Level 1 includes the ink of the pixel to the left and level 2 also includes the one above. The renderer takes the maximum coverage inside each glyph before splitting grayscale planes. This adds work per pixel for heavier weights without allocating another bitmap, changing glyph metrics or invalidating the section cache.

Sync status reads local state. A manual request from Settings opens the selected EPUB through the reader so both entry points use the same mapping and release the same caches before TLS. The protocol uses its existing position anchor. `BookProgress` measures visible progress at the page end. `SyncEngine` keeps a single receipt in `/.crosspoint/sync-receipt.json` with the account identifier, book path and trusted timestamp. A later confirmed exchange for another book replaces it. Sleep and manual uploads share metadata policy and serialization. Plugin draining cannot confirm a reading position.

When merging upstream reader or sync changes, check section cache geometry, passage restoration, file replacement, menu routing, Wi-Fi restart order and the request body together. Run `PYTHONPATH=scripts .venv/bin/python tests/ui.py --atelier` after building the A4 and X4 simulators. The fixtures use generated books and fail closed on unmatched HTTP requests. Check e-paper refresh, free heap during Wi-Fi, touch alignment and SD replacement on hardware before publishing.
