# LemurInk changes

## v0.1.5 — 2027-01-02

- Kept the reader status-bar and toolbar chapter titles synced with the current page, including multiple chapter anchors in one EPUB spine item.
- Enabled wolfSSL SHA-384 so verified HTTPS and OTA manifest downloads work with GitHub's ECDSA-SHA384 certificate chain.
- Enabled public OTA metadata for the scoped frontlit A4 v0.1.5 release.

## v0.1.4 — 2027-01-02

- Removed the decorative bar from shared Lyra section headers.
- Tightened the Lyra Settings landing page header spacing and kept Back and list touch boundaries separate.
- Made A4 OTA failures identify an unavailable server or invalid update information and added retry without leaving the update screen.
- Enabled public OTA metadata for the scoped frontlit A4 v0.1.4 release.

## v0.1.3 — 2027-01-02

- Moved manual A4 update checking and installation to **Settings → Firmware**. A missing update manifest now reports no updates instead of a failure.
- Kept the PocketInk-named OTA alias so v0.1.1 readers can discover v0.1.3 and later releases.
- Made Literata the default and only built-in A4 book font, removing the duplicate built-in Noto Sans data. Other targets retain Noto Sans. Existing A4 installations using built-in Noto Sans switch to Literata on upgrade.
- Switched the A4 sleep-screen day numeral to the antialiased Literata face.
- Added a curated static font catalog at `https://lemur.ink/fonts.json` with direct `.cpfont` downloads on the website and the existing checked on-device installer.
- Physical acceptance of this candidate remains a release follow-up.

## v0.1.2 — 2027-01-02

- Renamed GitHub releases and application artifacts to LemurInk. The v0.1.2 OTA manifest uses an identical PocketInk-named alias so v0.1.1 readers can update; the new OTA client accepts both prefixes for later releases.
- Added the verified A4 factory image to the release package for browser-based first installation.
- Added automatic factory-image fallback for incompatible apps and boot configurations, with two full-flash reads and explicit saved-backup confirmation before writing.
- Physical acceptance of this candidate remains a release follow-up.

## v0.1.1 — 2027-01-02

- Added fractional text-weight coverage for ordinary and scaled glyphs.
- Added built-in Literata for the A4 in 12, 14, 16 and 18 pt, including Polish text and all four styles.
- Refined the PocketInk sleep screen with a regular day numeral, a larger wake hint, striped-tail reading progress and a centered 210 px wordmark.
- Enabled manual public OTA for the scoped stable frontlit A4 release. The manifest remains version- and device-scoped; beta, unattended updates and other profiles stay disabled.
- Added a clear no-new-updates message for disabled, matching and up-to-date manifests.
- Verified 13 Python tests, 1,464 native tests, simulator scenarios, all catalog firmware builds and local public-release packaging. Physical acceptance of this candidate remains a release follow-up.

## v0.1.0 — 2027-01-01

- Added the PocketInk boot and default sleep mark, About version and local web identity.
- Integrated six native macOS simulator profiles with persistent private cards, a sample story and screenshot tests.
- Added a hardware catalog, four distinct development builds, verified packaging and guarded USB commands.
- Disabled CrossPoint network firmware discovery. Manual recovery remains available where supported.
- Added the Astro installation site, Firefox tests and approval-gated release and Pages workflows.
- Added a private, manual stable OTA client for the frontlit A4 with verified HTTPS, exact device/layout selection, image SHA-256 and first-boot rollback. The owner verified update and rollback. Public OTA remains disabled.

The A4 release is owner-approved with the remaining bench and license questions disclosed in RELEASING.md. Other profiles remain unverified.
