import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock
import sys
import xml.etree.ElementTree as ET

from tools import package_wup


class WupMetadataTests(unittest.TestCase):
    def test_app_xml_contains_requested_title_identity(self):
        xml = package_wup.app_xml(
            "0005000012345678", "12345678", "000500101000400A", 20811
        )
        root = ET.fromstring(xml)
        self.assertEqual(root.findtext("title_id"), "0005000012345678")
        self.assertEqual(root.findtext("group_id"), "12345678")

    def test_meta_xml_is_well_formed_and_escapes_text(self):
        xml = package_wup.meta_xml(
            "0005000012345678", "12345678", "CVREBIRTH", "TST",
            "Castlevania & ReBirth", "Community <Port>", "000500101000400A"
        )
        root = ET.fromstring(xml)
        self.assertEqual(root.findtext("longname_en"), "Castlevania & ReBirth")
        self.assertEqual(root.findtext("publisher_en"), "Community <Port>")
        self.assertEqual(root.findtext("title_id"), "0005000012345678")

    def test_generated_artwork_has_expected_tga_dimensions(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "icon.tga"
            package_wup.write_tga(path, 16, 8, "icon")
            data = path.read_bytes()
            self.assertEqual(data[2], 2)
            self.assertEqual(int.from_bytes(data[12:14], "little"), 16)
            self.assertEqual(int.from_bytes(data[14:16], "little"), 8)
            self.assertEqual(data[16], 24)
            self.assertEqual(len(data), 18 + 16 * 8 * 3)

    def test_validate_game_dir_requires_complete_wad_extraction(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name in ("main.dol", "tmd.bin", "ticket.bin"):
                (root / name).write_bytes(b"test")
            with self.assertRaises(SystemExit):
                package_wup.validate_game_dir(root)
            (root / "content").mkdir()
            package_wup.validate_game_dir(root)

    def test_package_writes_valid_wup_zip_after_nuspacker(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            rpx = root / "CastlevaniaReBirth.rpx"
            rpx.write_bytes(b"RPX")
            jar = root / "NUSPacker.jar"
            jar.write_bytes(b"JAR")
            game = root / "game"
            game.mkdir()
            for name in ("main.dol", "tmd.bin", "ticket.bin"):
                (game / name).write_bytes(b"test")
            (game / "content").mkdir()
            output = root / "CastlevaniaReBirth-WiiU.wup"

            def fake_nuspacker(command, check):
                packed = Path(command[command.index("-out") + 1])
                packed.mkdir(parents=True)
                for name in ("title.tmd", "title.tik", "title.cert", "00000000.app"):
                    (packed / name).write_bytes(b"package-data")

            argv = [
                "package_wup.py", "--rpx", str(rpx), "--game-dir", str(game),
                "--nuspacker-jar", str(jar), "--title-id", "0005000012345678",
                "--product-code", "CVREBIRTH", "--group-id", "12345678",
                "--company-code", "TST", "--common-key", "A" * 32,
                "--output", str(output),
            ]
            with mock.patch.object(sys, "argv", argv), mock.patch.object(
                package_wup.subprocess, "run", side_effect=fake_nuspacker
            ):
                self.assertEqual(package_wup.main(), 0)

            self.assertTrue(output.is_file())
            with zipfile.ZipFile(output) as archive:
                self.assertIsNone(archive.testzip())
                names = set(archive.namelist())
                self.assertIn("INSTALL.txt", names)
                self.assertIn("title.tmd", names)
                self.assertIn("title.tik", names)
                self.assertIn("title.cert", names)
                self.assertIn("00000000.app", names)


if __name__ == "__main__":
    unittest.main()
