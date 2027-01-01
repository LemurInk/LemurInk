# USB installation safety

**No reader is hardware verified.** Do not write a physical device without specific approval. The local writer is a development tool for the frontlit EEGOREAD A4. It does not convert stock readers to a new partition layout. A matching ESP32-S3 alone cannot identify a reader.

1. Copy your books and SD card separately. Check the model, panel, power and recovery instructions. Close serial monitors.
2. Run `make backup` without PORT to list USB ports. It stops before connecting. For an authorized read, select the exact port with `make backup PORT=/dev/cu.YOUR_PORT`. DEVICE defaults to eego. Other keys come from config/devices.json. Opening the ROM can reset the reader.
3. Two 16 MiB reads must agree. Keep the private backups directory off shared storage. In its timestamped directory run `shasum -a 256 -c flash.sha256`. Protect the dump like a password.
4. Build locally with `make build-eego`. Inspect the image with `.venv/bin/python scripts/firmware.py verify eego_a4`. Check the generated manifest and digest in .artifacts/development.
5. Only after explicit bench approval, run `make flash-eego PORT=/dev/cu.YOUR_PORT`. The command takes its own backup, checks compatibility in the same session and requests an interactive phrase containing the image hash prefix. Decline if the model, image or offset differs. After readback, restart manually and inspect Settings → Firmware. Use `make monitor PORT=/dev/cu.YOUR_PORT` at 115200 baud.

The selected profiles use 16 MiB flash and [partitions.csv](partitions.csv). Packaging compares the application, generated table and factory image. The writer requires the exact boot region, partition table at 0x8000, factory app0 selector at 0xe000 and a valid installed image carrying the same board tag. Only app0 at 0x10000 with capacity 0x640000 is eligible. The factory image is a local reference. Do not send it to the reader.

Both paths reject unexpected chips, security flags, flash encryption indicators, unknown layouts and unverified images. No eFuse changes, full erase, bootloader write or automatic fallback. App0 is active and an interruption can prevent boot. A blank, untagged, differently partitioned or protected reader must stop here. Follow [recovery](RECOVERY.md) and the [Espressif flash documentation](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/basic-commands.html).

The browser requires a secure context and Web Serial. The public site accepts only approved profiles and validated releases, including when you select a local file.

For an experimental update on a frontlit EEGOREAD A4, run `./build_a4.sh` and then `make website`. Open **Installation** on the local server. Choose **Local BIN file** and select `build/PocketInk-A4.bin`. Leave `build/PocketInk-A4.json` in place so the server can load the expected digest and layout. Reload the page after each build and compare the SHA-256 with the script output.

Confirm your verified external backup before connecting. Only after explicit bench approval, review the selected image and confirm the write. Keep the page open and the cable connected until readback succeeds. Restart manually and check Settings → Firmware. The command-line fallback above is restricted to the A4 development workflow.
