from pathlib import Path
import json
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

import convert_icon
import firmware as fw
import pocket
import usb


class PocketTests(unittest.TestCase):
    def test_missing_toolchain(self):
        with tempfile.TemporaryDirectory() as work:
            result = subprocess.run([sys.executable, Path("scripts/doctor.py").resolve()], cwd=work,
                                    env={"PATH": "", "PLATFORMIO_CORE_DIR": work}, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        for missing in ("git", "project Python environment", "cmake"):
            self.assertIn("Missing " + missing, result.stderr)
        self.assertNotIn("Traceback", result.stderr)

    def test_svg_transparency_is_white(self):
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "transparent.svg"
            source.write_text('<svg xmlns="http://www.w3.org/2000/svg" width="2" height="2">'
                              '<rect x="1" y="1" width="1" height="1" fill="#000"/></svg>')
            image = convert_icon.load_image(str(source), 2, 2)
            self.assertEqual(sorted(image.convert("L").getdata()), [0, 255, 255, 255])

    def test_profiles(self):
        ini = Path("platformio.ini").read_text()
        sim = Path("simulator/macos.ini").read_text()
        self.assertEqual(len(set(d["sim"] for d in pocket.DEVICES.values())), 6)
        for d in pocket.DEVICES.values():
            self.assertIn("[env:" + d["env"] + "]", ini)
            self.assertIn("[env:" + d["sim"] + "]", sim)
            self.assertEqual("Touch" in d["capabilities"], d["chip"] == "ESP32-S3")

    def test_channels(self):
        self.assertEqual(pocket.CATALOG["channels"][0], "stable")
        for version in ("v1.1", "v01.1.1", "v1.0.0-dev", "v1.0.0-beta.0", "v1.2.3/../"):
            self.assertIsNone(fw.TAG.fullmatch(version))
        for channel in ("beta", "nightly"):
            self.assertEqual(fw.TAG.fullmatch("v1.0.0-" + channel + ".1")[2], channel)
        with tempfile.TemporaryDirectory() as work:
            fw.index(Path(work))
            self.assertEqual(json.loads((Path(work) / "catalog.json").read_text()), [])
            self.assertFalse(json.loads((Path(work) / "ota.json").read_text())["enabled"])

    def test_private_ota_trial_is_separate_from_public_index(self):
        d = pocket.DEVICES["eego"]
        data = b"private trial image"
        name = "lemurink-v0.1.0-eegoread-a4"
        manifest = dict(device=d["id"], board=d["board"], chip=d["chip"], version="0.1.0", channel="stable",
                        binary=name + ".bin", manifest=name + ".json", size=len(data), sha256=fw.sha(data),
                        layout=dict(offset=fw.APP, capacity=fw.LIMIT, table=fw.TABLE, selector=fw.SELECTOR,
                                    boot="0" * 64))
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root / manifest["binary"]).write_bytes(data)
            (root / manifest["manifest"]).write_text(json.dumps(manifest))
            with patch("firmware.verify_image"):
                with self.assertRaisesRegex(ValueError, "Unapproved release"):
                    fw.index(root)
                fw.index(root, private_trial=True)
            ota = json.loads((root / "ota.json").read_text())
            self.assertTrue(ota["enabled"])
            self.assertEqual([m["device"] for m in ota["releases"]], [d["id"]])
            (root / manifest["manifest"]).write_text(json.dumps(dict(manifest, version="0.1.6")))
            with self.assertRaisesRegex(ValueError, "Unapproved release"):
                fw.index(root)
            self.assertFalse(fw.approved(d, "v0.1.3-beta.1"))

    def test_public_ota_is_scoped_to_stable_a4_release(self):
        d = pocket.DEVICES["eego"]
        data = b"public release image"
        name = "lemurink-v0.1.5-eegoread-a4"
        manifest = dict(device=d["id"], board=d["board"], chip=d["chip"], version="0.1.5", channel="stable",
                        binary=name + ".bin", manifest=name + ".json", size=len(data), sha256=fw.sha(data),
                        layout=dict(offset=fw.APP, capacity=fw.LIMIT, table=fw.TABLE, selector=fw.SELECTOR,
                                    boot="0" * 64))
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root / manifest["binary"]).write_bytes(data)
            (root / manifest["manifest"]).write_text(json.dumps(manifest))
            with patch("firmware.verify_image"):
                fw.index(root)
            ota = json.loads((root / "ota.json").read_text())
            self.assertTrue(ota["enabled"])
            self.assertEqual([m["device"] for m in ota["releases"]], [d["id"]])
            self.assertEqual(ota["releases"][0]["binary"], "pocketink-v0.1.5-eegoread-a4.bin")
            self.assertEqual((root / ota["releases"][0]["binary"]).read_bytes(), data)
            catalog = json.loads((root / "catalog.json").read_text())
            self.assertEqual(catalog[0]["binary"], manifest["binary"])
        self.assertTrue(fw.approved(d, "v0.1.5"))
        self.assertFalse(fw.approved(d, "v0.1.4"))
        self.assertFalse(fw.approved(d, "v0.1.3"))
        self.assertFalse(fw.approved(d, "v0.1.0"))
        release = Path("platformio.ini").read_text().split("[env:eego_a4-gh_release]", 1)[1].split("[env:", 1)[0]
        self.assertIn("-DPOCKETINK_OTA_ENABLED=1", release)
        self.assertNotIn("-DPOCKETINK_PUBLIC_RELEASE=1", release)
        public = Path("platformio.ini").read_text().split("[env:eego_a4-public_release]", 1)[1].split("[env:", 1)[0]
        self.assertIn("-DPOCKETINK_PUBLIC_RELEASE=1", public)

    def test_factory_asset_is_indexed_and_checked(self):
        d = pocket.DEVICES["eego"]
        data = b"factory release image"
        name = "lemurink-v0.1.5-eegoread-a4"
        header = bytes(fw.APP)
        layout = dict(offset=fw.APP, capacity=fw.LIMIT, table=fw.sha(header[0x8000:0x8c00]),
                      selector=fw.sha(header[0xe000:fw.APP]), boot=fw.sha(header[:0x8000]))
        manifest = dict(device=d["id"], board=d["board"], chip=d["chip"], version="0.1.5", channel="stable",
                        binary=name + ".bin", factory=name + "-factory.bin", manifest=name + ".json",
                        size=len(data), sha256=fw.sha(data), layout=layout)
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root / manifest["binary"]).write_bytes(data)
            (root / manifest["factory"]).write_bytes(header + data)
            (root / manifest["manifest"]).write_text(json.dumps(manifest))
            with patch("firmware.verify_image"), patch("firmware.check_layout"):
                fw.index(root)
            self.assertEqual(json.loads((root / "catalog.json").read_text())[0]["factory"], manifest["factory"])
            (root / manifest["factory"]).write_bytes(b"x" + header[1:] + data)
            with patch("firmware.verify_image"), patch("firmware.check_layout"):
                with self.assertRaisesRegex(ValueError, "unsupported layout"):
                    fw.index(root)

    def test_enabled_ota_manifest_excludes_other_devices_and_channels(self):
        a4 = dict(pocket.DEVICES["eego"], hardware=True)
        other = dict(pocket.DEVICES["metalio"], hardware=True)
        specs = [(a4, "0.1.5", "stable", b"a4 stable"), (other, "0.1.3", "stable", b"other stable"),
                 (a4, "0.1.3-beta.1", "beta", b"a4 beta")]
        with tempfile.TemporaryDirectory() as work, patch.dict(fw.DEVICES, {"eego": a4, "metalio": other}):
            root = Path(work)
            for device, version, channel, data in specs:
                name = f"lemurink-v{version}-{device['id']}"
                manifest = dict(device=device["id"], board=device["board"], chip=device["chip"], version=version,
                                channel=channel, binary=name + ".bin", manifest=name + ".json", size=len(data),
                                sha256=fw.sha(data), layout=dict(offset=fw.APP, capacity=fw.LIMIT, table=fw.TABLE,
                                                                selector=fw.SELECTOR, boot="0" * 64))
                (root / manifest["binary"]).write_bytes(data)
                (root / manifest["manifest"]).write_text(json.dumps(manifest))
            with patch("firmware.verify_image"):
                fw.index(root)
            self.assertEqual(len(json.loads((root / "catalog.json").read_text())), 3)
            ota = json.loads((root / "ota.json").read_text())
            self.assertTrue(ota["enabled"])
            self.assertEqual([(m["device"], m["channel"]) for m in ota["releases"]], [(a4["id"], "stable")])

    def test_protected(self):
        rom = Mock(CHIP_NAME="ESP32-S3", secure_download_mode=False)
        rom.get_secure_boot_enabled.return_value = rom.get_flash_encryption_enabled.return_value = False
        for flags, cnt, chip in [(1, 0, 9), (4, 0, 9), (0, 1, 9), (0, 0, 5)]:
            rom.get_security_info.return_value = dict(flags=flags, flash_crypt_cnt=cnt, chip_id=chip)
            with self.assertRaises(ValueError):
                usb.check_security(rom, pocket.DEVICES["eego"])

    def test_no_port(self):
        with patch("usb.list_ports.comports", return_value=[]), patch("usb.esptool.detect_chip") as detect:
            with self.assertRaises(ValueError):
                usb.main("flash-eego")
            detect.assert_not_called()

    @unittest.skipUnless(Path(".pio/build/eego_a4/firmware.bin").exists(), "Build A4 for image integration")
    def test_real_image(self):
        d = pocket.DEVICES["eego"]
        data, m = fw.inspect(d, d["env"])
        with self.assertRaisesRegex(ValueError, "Wrong board"):
            fw.checked_app(data + b"CROSSPOINT-BOARD-V1:x4pro;", d["chip"], "x4pro")
        for wrong in ("metalio", "x4"):
            with self.assertRaises(ValueError):
                fw.verify_image(data, pocket.DEVICES[wrong], m["version"])
        with self.assertRaises(ValueError):
            fw.verify_image(data[:-1], d, m["version"])
        with self.assertRaises(ValueError):
            usb.compatible(data, m)

    def test_bad_selector(self):
        layout = dict(offset=fw.APP, capacity=fw.LIMIT, table=fw.TABLE, selector="", boot="")
        with self.assertRaises(ValueError):
            fw.check_layout(layout)
        layout.update(selector=fw.SELECTOR)
        with self.assertRaises(ValueError):
            fw.check_layout(layout)

    def test_eligibility(self):
        self.assertFalse(fw.approved(dict(hardware=True, build=True, simulated=False)))

    @unittest.skipUnless(Path(".pio/build/eego_a4/firmware.factory.bin").exists(), "Build A4 for layout checks")
    def test_installed_application(self):
        d = pocket.DEVICES["eego"]
        _, meta = fw.inspect(d, d["env"])
        factory = Path(".pio/build/eego_a4/firmware.factory.bin").read_bytes()
        dump = factory.ljust(usb.SIZE, b"\xff")
        usb.compatible(dump, meta)
        with self.assertRaisesRegex(ValueError, "active slot"):
            usb.compatible(dump[:0xe000] + b"\x02" + dump[0xe001:], meta)
        with self.assertRaisesRegex(ValueError, "Wrong board"):
            usb.compatible(dump, dict(meta, board="x4pro"))
