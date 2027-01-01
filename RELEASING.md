# Release procedure

No PocketInk release is approved. Keep development images private. Never publish from an unreviewed branch.

1. Complete [physical acceptance](TESTING.md). Record the tested hardware revision and supporting evidence. Only change the matching device's hardware flag after sign-off. The catalog also requires build and simulator verification. A4 Lite needs independent proof of retail board equivalence.
2. Resolve the outstanding source and license questions recorded by [CrossPoint](licenses/README.md), including the hyphenation patterns and prebuilt platform libraries. Keep corresponding sources, pinned submodules, build scripts and third-party notices available. Review generated LICENSE files for every environment.
3. Set the base version in platformio.ini and update CHANGELOG.md. Run the tests and compare the SDK revision and [baseline](config/devices.json). Inspect the generated app and development manifests. Development builds are excluded from the release catalog.
4. Protect release tags and configure required reviewers for **firmware-release** and **github-pages** on GitHub before using them. Restrict publish permissions. Obtain separate approval for push, release and Pages deployment.
5. On the approved stable commit create an annotated tag of the form `vMAJOR.MINOR.PATCH`, optionally followed by `-beta.N` or `-nightly.N`, where N starts at 1. Push only that reviewed tag after approval. No scheduled task publishes firmware.

The tag workflow repeats CI, generates a temporary PlatformIO configuration for the tag, builds release environments and packages only eligible profiles. It stops before publication if none qualify. Each app has a per-device JSON manifest and SHA-256 file. The manifest includes its board, chip, date, commit, version, channel, upstream revision, layout digests, requirement and compatibility notes. The workflow adds source notices and the changelog. Beta and nightly releases are prereleases.

After approval, GitHub Releases hosts the files. The Pages workflow retrieves up to 20 published releases, checks the manifests and serves validated assets locally under /firmware/. The binary and manifest fields are paths relative to that directory. The web catalog defaults to stable. The OTA catalog excludes nightly and stays disabled. Use the manual Pages workflow for a website-only deployment after approval.

If a check fails, keep the artifacts unpublished, correct the source and create a fresh reviewed tag. Do not rewrite an existing public tag.
