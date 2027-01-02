# Release procedure

The owner approved release `v0.1.5` and public OTA for the frontlit A4 on 2027-01-02 after reviewing the page-aware chapter title fix, the wolfSSL SHA-384 TLS fix for GitHub's ECDSA-SHA384 chain and local host verification, building on the earlier owner-reported `v0.1.0` private OTA and rollback evidence and the `v0.1.4` OTA error reporting. This is a version-scoped owner exception recorded in `approvedRelease` and `publicOtaRelease` (`v0.1.5`). Live public OTA on this candidate, the remaining physical bench checklist and the license questions below remain disclosed and uncompleted, not marked verified or resolved. Firmware before `v0.1.5` lacks SHA-384 and cannot fetch GitHub's OTA manifest until updated locally over SD or USB. Other devices and later releases require their own approval. Never publish from an unreviewed branch.

1. Complete [physical acceptance](TESTING.md). Record the tested hardware revision and supporting evidence. Only change the matching device's hardware flag after sign-off. The catalog also requires build and simulator verification. A4 Lite needs independent proof of retail board equivalence.
2. Resolve the outstanding source and license questions recorded by [CrossPoint](licenses/README.md), including the hyphenation patterns and prebuilt platform libraries. Keep corresponding sources, pinned submodules, build scripts and third-party notices available. Review generated LICENSE files for every environment.
3. Set the base version in platformio.ini and update CHANGELOG.md. Run the tests and compare the SDK revision and [baseline](config/devices.json). Inspect the generated app and development manifests. Development builds are excluded from the release catalog.
4. Protect release tags and configure required reviewers for **firmware-release** on GitHub before using it. Restrict publish permissions. Obtain separate approval for push and release.
5. On the approved stable commit create an annotated tag of the form `vMAJOR.MINOR.PATCH`, optionally followed by `-beta.N` or `-nightly.N`, where N starts at 1. Push only that reviewed tag after approval. No scheduled task publishes firmware.

The tag workflow repeats CI, generates a temporary PlatformIO configuration for the tag, builds release environments and packages only eligible profiles. It stops before publication if none qualify. Each app has a per-device JSON manifest and SHA-256 file. The A4 package also includes the verified factory image used by the website for first installation. From `v0.1.2` onward, the catalog and factory image use LemurInk names; `ota.json` retains an identical PocketInk-named application alias so v0.1.1 readers can discover later releases, and v0.1.2+ clients accept both prefixes. The manifest includes its board, chip, date, commit, version, channel, upstream revision, layout digests, requirement and compatibility notes. The workflow adds source notices and the changelog. Beta and nightly releases are prereleases.

After approval, GitHub Releases hosts the files. Release packaging enables OTA metadata only for the stable frontlit A4 entry whose version matches `publicOtaRelease`; other packages keep OTA disabled. Website distribution and deployment are handled outside this repository.

If a check fails, keep the artifacts unpublished, correct the source and create a fresh reviewed tag. Do not rewrite an existing public tag.

## Private A4 OTA trial

This trial is for the frontlit EEGOREAD A4 (`eego_a4`) only. It does not change the hardware flag or authorize a public release. Every physical write requires separate approval. Keep the private CA, server key, local configuration and generated artifacts off public storage.

1. Create an HTTPS server certificate whose SAN contains the computer's LAN IP. Create `src/network/OtaPrivateConfig.local.h` (ignored by `*.local*`) with the manifest URL, its private root CA and a confirmation window:

   ```cpp
   #pragma once
   #define POCKETINK_OTA_MANIFEST_URL "https://192.0.2.10:8443/ota.json"
   #define POCKETINK_OTA_CONFIRM_DELAY_MS 15000
   inline const char otaPrivateRootCa[] = R"PEM(
   -----BEGIN CERTIFICATE-----
   ...private trial CA...
   -----END CERTIFICATE-----
   )PEM";
   #define POCKETINK_OTA_ROOT_CA otaPrivateRootCa
   ```

   Replace `192.0.2.10` with the actual LAN address. The client checks that CA and the server hostname/IP on every redirect. Do not disable verification for the trial.

2. Build and verify the A4 development image with `make build` and `.venv/bin/python scripts/firmware.py verify eego_a4`. This image has the manual **Settings → Firmware → Check for Updates** action. Install the baseline over USB or SD only after separate approval and a verified recovery backup.
3. Build the candidate with `.venv/bin/pio run -e eego_a4-gh_release`. Its stable version must be newer than the installed version; a stable `0.1.0` is newer than a `0.1.0-dev-...` baseline. Package it with `.venv/bin/python scripts/firmware.py private-trial v0.1.0`, replacing the tag with the actual base version. The command accepts only the frontlit A4 release environment and writes an enabled stable manifest under `.artifacts/ota-trial/TAG`.
4. Serve that exact directory over HTTPS with the configured certificate. With OpenSSL, run from the trial directory:

   ```sh
   openssl s_server -quiet -WWW -accept 8443 -cert server.crt -key server.key
   ```

5. On the reader select **Check for Updates**, join Wi-Fi, confirm the offered stable version and keep power connected until restart. The new slot must pass the manifest digest, exact board tag, size and ESP image checks before becoming the boot target. On first boot, wait for the `marked VALID` serial message, then check Settings → Firmware, reading, touch, buttons and frontlight.
6. Restore the baseline through an approved USB/SD write or prepare a newer candidate, then repeat the update. Reset the reader during the configured confirmation delay. The bootloader must change PENDING_VERIFY to ABORTED and restore the previous slot and version. Then repeat with the server stopped mid-download, an untrusted CA, a certificate for the wrong hostname/IP, an HTTP redirect, a wrong or missing board tag, a wrong size or SHA-256, an equal version and a downgrade. Each case must leave the previous slot selected. Record serial logs and slot state as evidence.

The existing tag workflow remains the distribution path after acceptance: it builds eligible devices, attaches each BIN, manifest and the generated `ota.json`, then waits for `firmware-release` approval. Further public OTA releases require a separate reviewed change to the A4 release build flag and the release manifest policy. Beta and unattended updates remain outside the approved flow.
