"""Verify committed art-source integrity; no claim of native compatibility."""
import hashlib
import json
from pathlib import Path
import re
import struct
import unittest

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "assets" / "transport" / "source"

class SourceAssetTests(unittest.TestCase):
    def setUp(self):
        self.models = json.loads((ART / "manifest.json").read_text(encoding="utf-8"))["models"]

    def test_inventory_and_hashes(self):
        self.assertEqual(len(self.models), 21)
        self.assertEqual(len({m["path"] for m in self.models}), len(self.models))
        self.assertEqual(sum(m["status"] == "source_only" for m in self.models), 16)
        for m in self.models:
            path = ART / m["path"]
            data = path.read_bytes()
            blob = b"blob " + str(len(data)).encode("ascii") + b"\0" + data
            self.assertEqual(hashlib.sha1(blob).hexdigest(), m["sha"], m["path"])
            self.assertTrue((ART / m["licenseFile"]).is_file())

    def test_glb_headers_and_horse_animation(self):
        for m in self.models:
            if not m["path"].endswith(".glb"):
                continue
            data = (ART / m["path"]).read_bytes()
            magic, version, size = struct.unpack_from("<4sII", data)
            self.assertEqual((magic, version, size), (b"glTF", 2, len(data)))
            length, kind = struct.unpack_from("<I4s", data, 12)
            self.assertEqual(kind, b"JSON")
            self.assertLessEqual(20 + length, len(data))
            gltf = json.loads(data[20:20+length])
            self.assertTrue(gltf.get("meshes"))
            if m["path"].endswith("Horse.glb"):
                self.assertTrue(gltf.get("skins"))
                names = [a.get("name", "") for a in gltf["animations"]]
                self.assertTrue(any("Walk" in n for n in names))
                self.assertTrue(any("Gallop" in n for n in names))

    def test_obj_material_dependencies(self):
        for m in self.models:
            if not m["path"].endswith(".obj"):
                continue
            path = ART / m["path"]
            lines = path.read_text(encoding="utf-8").splitlines()
            self.assertTrue(any(line.startswith("v ") for line in lines), m["path"])
            self.assertTrue(any(line.startswith("f ") for line in lines), m["path"])
            for line in lines:
                if line.startswith("mtllib "):
                    material = path.parent / line[7:].strip()
                    self.assertTrue(material.is_file(), str(material))
                    for matline in material.read_text(encoding="utf-8").splitlines():
                        if matline.startswith("map_Kd "):
                            self.assertTrue((material.parent / matline[7:].strip()).is_file())

    def test_catalogue_cpp_consistency(self):
        catalogue = json.loads((ROOT / "tools/modern_vehicles/modern_vehicles.json").read_text(encoding="utf-8"))["vehicles"]
        cpp = (ROOT / "source/extensions/LivingWorld/TransportCatalog.h").read_text(encoding="utf-8")
        rows = re.findall(r'^\s*\{(\d+), "([^"]+)", "([^"]+)", "([^"]+)", (true|false)\},$', cpp, re.MULTILINE)
        expected = [(str(v["id"]), v["name"], v["category"], v["nativeType"],
                     "true" if v["stageMode"] == "experimental" else "false") for v in catalogue]
        self.assertEqual(rows, expected)
        self.assertEqual(len({v["id"] for v in catalogue}), 188)

if __name__ == "__main__":
    unittest.main()
