# Architecture and ownership

The project retains CrossPoint's source tree and Git ancestry. [The device catalog](config/devices.json) maps commands, CI targets, verification states and display dimensions. Release metadata joins the catalog by device ID. Firmware flags remain in [platformio.ini](platformio.ini). FreeInk profiles and HAL definitions are authoritative for hardware.

| Boundary | Owner |
| --- | --- |
| Physical I/O and storage | lib/hal and the pinned freeink-sdk |
| EPUB parsing, fonts and rendering | lib/Epub, lib/EpdFont, lib/GfxRenderer and the SDK |
| UI and navigation | src/activities, src/components and the upstream activity manager |
| Networking, SD installation and recovery | src/network and src/activities/settings |
| Identity | src/PocketInk.h, STR_POCKETINK, the platformio.ini version and the shared book mark |
| Desktop | simulator/macos.ini, simulator/compat.py and scripts/pocket.py |
| Packaging and USB installation | scripts/firmware.py and scripts/usb.py |

The open book mark uses fixed-size renderer strokes with a bookmark cutout. The Firmware version string doubles as the packaging identity. Keep its format under test. The existing USB descriptors, plugin API, cache directories and sync server names retain their upstream identifiers.

The six SDL environments extend the official macOS sample. A pre-build hook patches only the environment's downloaded simulator files. It supplies unscaled layout, X3 dimensions, the glass-frame no-op and a failed calibration result. It allows SDL to choose software rendering for headless tests. The S31-only source is excluded. No new physical driver, rendering engine or storage format is introduced.

## Update boundary

An A4 development build exposes the existing manual update action only when its ignored private configuration enables `POCKETINK_OTA_ENABLED`. `OtaUpdater` streams the existing `ota.json` without buffering the document, accepts only enabled stable entries matching `eegoread-a4`, `eego_a4`, ESP32-S3 and the checked partition table/selector digests, and resolves the generated BIN name beside the manifest. The default URL is the latest LemurInk GitHub release. An ignored `src/network/OtaPrivateConfig.local.h` can supply a private HTTPS URL, CA and first-boot confirmation delay for the local trial.

OTA requests require a CA and verified HTTPS on every redirect, including the CDN; HTTP and HTTPS-to-HTTP transitions fail. Each transfer requires the existing 40 KB free/20 KB largest-block internal-heap preflight and enables full-record reservation when needed, with normal record growth as fallback. The image streams into the inactive app slot while its chip, exact board tag, length and manifest SHA-256 are checked. `esp_ota_end()` must also validate the image before `esp_ota_set_boot_partition()` selects it. A failed or interrupted transfer never changes the boot target. The parser is one checked heap allocation during the metadata request; neither the manifest nor the image is retained in RAM or on SD. Network activity belongs to the manual update flow and ends with its restart.

The pinned S3 `dio_opi` configuration enables `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`. A newly selected image starts as NEW, becomes PENDING_VERIFY on its first boot and becomes ABORTED if another boot occurs before confirmation. The A4 confirms the running image after storage, settings, display and activity initialization. The private trial delay leaves a controlled rollback window. This mechanism uses the standard A4 bootloader path; the raw `ota_boot::switchTo()` workaround remains specific to X3/X4. Actual rollback on the owner's A4 remains a physical release gate.

GitHub release builds have no private configuration and therefore leave `POCKETINK_OTA_ENABLED` at zero; release packaging still writes `ota.json` with enabled set to false. Public OTA, beta channels and unattended updates remain disabled until physical acceptance and a separate release-policy change. Manual SD and boot recovery code remain available. The USB tool has a narrower app0-only policy described in [FLASHING.md](FLASHING.md).

## Reader screens and upstream merges

The Atelier changes start from PocketInk develop `506af302340ef6c51c6d0d3835dca24a9360d90a`. Compare that revision when rebasing the reader. Lyra owns the shared monochrome drawing functions in `LyraTheme`. Existing activities own navigation, mapped input, screen lifetime and result callbacks. Noto Serif is the default UI font, including small labels and the status bar. The UI bitmaps retain the Noto Sans, Hebrew, Arabic and math symbol fallbacks. Atelier uses separate Noto Serif faces for headings, list titles and cover captions. The reader still uses the selected book font. The Lemur.ink wordmark comes from the full horizontal SVG rasterized on white at 312 × 80 and packed by `scripts/convert_icon.py`. The striped tail uses light and dark masks from `docs/images/brand/lemur-tail.svg`; the sleeping Lemur uses `lemur-sleep.png`. All are static bitmaps scaled without heap allocation. Regenerate the tail masks with these exact thresholds:

```sh
python3 scripts/convert_icon.py docs/images/brand/lemur-tail.svg lemur_tail 222 82 128
python3 scripts/convert_icon.py docs/images/brand/lemur-tail.svg lemur_tail_base 222 82 240
```

Home reads the current recent file. Library resolves only visible records, closes its index before reading progress or cover images and restores the selection by path. The activity manager keeps one in-memory return position. Matching that path can require scanning the index after a reorder. Lyra uses the striped Lemur tail in decorative bands and splash screens; placeholder covers contain only the title, a short rule and a border. The EPUB viewport reserves space for the enabled status and progress strips before pagination so page elements, links, highlights and hit tests agree. Chapter openings use the same text area as subsequent pages. Readers keep the existing 4, 6 and 10 byte progress formats. A staged write is closed and reread before the old file moves to a backup. Reopen recovers the backup if installation of the new record was interrupted. The typography preview owns up to 256 bytes of whole words for one visit. It borrows the title and author from the suspended reader.

The reader and preview apply the saved `textWeight` level in a scoped renderer setting. Level 0 keeps the original raster. Level 1 includes the ink of the pixel to the left and level 2 also includes the one above. The renderer takes the maximum coverage inside each glyph before splitting grayscale planes. This adds work per pixel for heavier weights without allocating another bitmap, changing glyph metrics or invalidating the section cache.

Sync status reads local state. A manual request from Settings opens the selected EPUB through the reader so both entry points use the same mapping and release the same caches before TLS. The protocol uses its existing position anchor. `BookProgress` measures visible progress at the page end. `SyncEngine` keeps a single receipt in `/.crosspoint/sync-receipt.json` with the account identifier, book path and trusted timestamp. A later confirmed exchange for another book replaces it. Sleep and manual uploads share metadata policy and serialization. Plugin draining cannot confirm a reading position.

When merging upstream reader or sync changes, check section cache geometry, passage restoration, file replacement, menu routing, Wi-Fi restart order and the request body together. Run `PYTHONPATH=scripts .venv/bin/python tests/ui.py --atelier` after building the A4 and X4 simulators. The fixtures use generated books and fail closed on unmatched HTTP requests. Check e-paper refresh, free heap during Wi-Fi, touch alignment and SD replacement on hardware before publishing.
