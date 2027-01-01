# Recovery

Keep the device powered and save the exact error, model, panel revision, selected manifest and last confirmed step. Never post raw backups, credentials or unsanitized HTTP logs.

- **Before a write** disconnect the serial session, close competing programs and restart normally. A blocked security or layout check requires manufacturer guidance.
- **After interruption** keep the cable stable. Check whether normal startup and Settings → Firmware work. If they do, verify the version and SD contents. A partial application can be rejected by the normal writer.
- **If startup fails** use the manufacturer's documented recovery procedure for the specific board. Confirm the ROM is accessible and the backup belongs to that same unit. Check its SHA-256 offline. Do not erase, unlock, edit eFuses, write a factory image or substitute another model's offsets.
- **If the image is corrupt or the boot slot is unknown** stop and arrange supervised recovery. A safe per-model factory restore and rollback have not yet been validated. There is deliberately no one-click restore command.

A successful serial readback alone cannot establish bootability. Complete [physical acceptance](TESTING.md) after recovery.
