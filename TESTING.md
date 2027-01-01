# Verification

From a configured checkout, run these steps in order. A real A4 development image enables the integration tests. They never use a real serial port.

```sh
make build
.venv/bin/python scripts/firmware.py verify eego_a4
make test
make test-ui
make lint
.venv/bin/pio check -e eego_a4 --fail-on-defect high
```

The native CMake tests exercise the reader, state, rendering and networking. Python tests check profiles, release eligibility, channels, device security, images and layout. The simulator tests create a new card per case, check serial screen text, capture fixed-size grayscale screens and compare two page hashes from tests/a4.sha256. Review changes in .artifacts/ui/read before accepting new hashes. Boot and sleep are asserted from screen text because those transitions can complete before SDL presents a frame. The wake screen is captured after relaunch.

To repeat all six desktop profiles, run the following from the root.

```sh
for key in eego eego-lite metalio x3 x4 x4-pro; do
  make "sim-build-$key" || exit 1
done
PYTHONPATH=scripts .venv/bin/python tests/ui.py eego eego-lite metalio x3 x4 x4-pro
```

Firefox checks static output, responsive navigation and the installer at eight widths. Isolated responses serve a genuine development image, with serial access mocked. Tests cover unsupported browsers, missing artifacts, permission denial, protected devices and interrupted writes. They never assert a successful physical flash. Without an A4 image, image-specific cases skip. CTest logs are in build/test/Testing/Temporary, browser captures in website/test-results and simulator evidence in .artifacts/ui.

## Physical acceptance checklist

Obtain explicit approval before a bench write. Record the model, panel revision, chip, build SHA, app digest, test conditions and result for each item.

- [ ] Back up the SD card and verify the private flash dump. Confirm access to the manufacturer's recovery mode.
- [ ] Confirm cold boot, restart and the version under Settings → Firmware. Check recovery after a controlled interruption only on a designated test unit with an approved recovery plan.
- [ ] Check refresh, ghosting, corners, logo and sleep screen in portrait, inverted portrait and both landscape orientations.
- [ ] Exercise touch edges, swipes and every hardware button. Verify models without touch remain navigable.
- [ ] Open a large EPUB, change typography, turn pages and resume after sleep. Verify SD contents and cached progress after restart.
- [ ] Test Wi-Fi failure and reconnection, USB enumeration, transfer and serial logs. Confirm OTA remains unavailable.
- [ ] Check light control only where fitted, including warm and cool channels. Confirm absence of light settings on the lightless A4.
- [ ] Record boot and page-turn times, battery drain across a reading session and overnight sleep, repeated wake reliability and free heap under load.
- [ ] Verify a documented return to working firmware, then attach sanitized evidence before revising catalog flags.
