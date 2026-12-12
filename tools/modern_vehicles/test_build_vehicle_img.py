import tempfile
from pathlib import Path
import unittest
from build_vehicle_img import HEADER, ENTRY, SECTOR, read_directory, rebuild

class ImgTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / "original.img"
        self.output = self.root / "new.img"
        table = HEADER.pack(b"VER2", 3)
        table += ENTRY.pack(1, 1, 0, b"infernus.dff")
        table += ENTRY.pack(2, 1, 0, b"infernus.txd")
        table += ENTRY.pack(3, 1, 0, b"other.dat")
        self.original = table.ljust(SECTOR, b"\0") + b"A"*SECTOR + b"B"*SECTOR + b"C"*SECTOR
        self.source.write_bytes(self.original)

    def test_expanding_pair_keeps_other_entry(self):
        replacement = {"infernus.dff": b"D"*(SECTOR+3), "infernus.txd": b"T"*31}
        rebuild(self.source, replacement, self.output)
        self.assertEqual(self.source.read_bytes(), self.original)
        with self.output.open("rb") as f:
            entries = read_directory(f)
            self.assertEqual([(e[1], e[2]) for e in entries], [(1,2),(3,1),(4,1)])
            f.seek(4*SECTOR)
            self.assertEqual(f.read(SECTOR), b"C"*SECTOR)

    def test_missing_entry(self):
        with self.assertRaises(ValueError):
            rebuild(self.source, {"unknown.dff": b"x"}, self.output)
        self.assertFalse(self.output.exists())

    def test_existing_output(self):
        self.output.write_bytes(b"keep")
        with self.assertRaises(FileExistsError):
            rebuild(self.source, {"infernus.dff": b"x"}, self.output)
        self.assertEqual(self.output.read_bytes(), b"keep")

    def test_original_cannot_be_target(self):
        with self.assertRaises(ValueError):
            rebuild(self.source, {"infernus.dff": b"x"}, self.source)
        self.assertEqual(self.source.read_bytes(), self.original)

    def test_truncated_source(self):
        self.source.write_bytes(self.original[:-1])
        with self.assertRaises(ValueError):
            rebuild(self.source, {"infernus.dff": b"x"}, self.output)
        self.assertFalse(self.output.exists())

if __name__ == "__main__":
    unittest.main()
