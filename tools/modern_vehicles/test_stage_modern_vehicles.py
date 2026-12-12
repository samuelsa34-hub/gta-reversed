import json
from pathlib import Path
import struct
import tempfile
import unittest
from stage_modern_vehicles import CATALOG, plan, stage

class VehiclePackTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.ide = self.root / "vehicles.ide"
        self.ide.write_text("cars\n411, infernus, infernus, car\nend\n")
        self.assets = self.root / "assets"
        self.folder = self.assets / "411"
        self.folder.mkdir(parents=True)
        for name, kind in [("infernus.dff", 0x10), ("infernus.txd", 0x16)]:
            (self.folder / name).write_bytes(struct.pack("<III", kind, 4, 0) + b"test")
        self.catalog = json.loads(CATALOG.read_text(encoding="utf-8"))

    def test_stage_and_no_overwrite(self):
        entries = plan(self.ide, self.assets, self.catalog)
        self.assertEqual(len(entries), 1)
        output = self.root / "staged"
        stage(entries, output)
        self.assertEqual((output / "infernus.dff").read_bytes(),
                         (self.folder / "infernus.dff").read_bytes())
        with self.assertRaises(FileExistsError):
            stage(entries, output)

    def test_experimental_slot_and_native_type(self):
        self.folder.rename(self.assets / "520")
        folder = self.assets / "520"
        (folder / "infernus.dff").rename(folder / "hydra.dff")
        (folder / "infernus.txd").rename(folder / "hydra.txd")
        self.ide.write_text("cars\n520, hydra, hydra, plane\nend\n")
        with self.assertRaises(ValueError):
            plan(self.ide, self.assets, self.catalog)
        self.assertEqual(len(plan(self.ide, self.assets, self.catalog, True)), 1)
        self.ide.write_text("cars\n520, hydra, hydra, car\nend\n")
        with self.assertRaises(ValueError):
            plan(self.ide, self.assets, self.catalog, True)

    def test_missing_pair(self):
        (self.folder / "infernus.txd").unlink()
        with self.assertRaises(ValueError):
            plan(self.ide, self.assets, self.catalog)

    def test_bad_header(self):
        (self.folder / "infernus.dff").write_bytes(b"not renderware")
        with self.assertRaises(ValueError):
            plan(self.ide, self.assets, self.catalog)

    def test_shared_texture(self):
        self.ide.write_text("cars\n411, infernus, infernus, car\n412, voodoo, infernus, car\nend\n")
        with self.assertRaises(ValueError):
            plan(self.ide, self.assets, self.catalog)

    def test_additional_parts(self):
        (self.folder / "handling.dat").write_text("extra")
        with self.assertRaises(ValueError):
            plan(self.ide, self.assets, self.catalog)

if __name__ == "__main__":
    unittest.main()
