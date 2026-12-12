import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]

class ExpandedCatalogueTests(unittest.TestCase):
    def setUp(self):
        self.catalog = json.loads((ROOT / "tools/modern_vehicles/expanded_catalogue.json").read_text(encoding="utf-8"))
        self.entries = self.catalog["vehicles"]

    def test_count_identity_and_deduplication(self):
        self.assertGreater(len(self.entries), 1350)
        self.assertEqual(len({e["key"] for e in self.entries}), len(self.entries))
        self.assertEqual(len({re.sub(r"[^a-z0-9]", "", e["label"].lower()) for e in self.entries}), len(self.entries))
        self.assertEqual([e["key"] for e in self.entries], sorted(e["key"] for e in self.entries))

    def test_unassigned_native_ids(self):
        road = [e for e in self.entries if e["source"] == "VehiclesDB"]
        self.assertEqual(len(road), 1600)
        self.assertTrue(all(e["donor"] == 0 and e["status"] == "candidate" for e in road))
        self.assertTrue(all(e["status"] == "candidate" for e in self.entries))

    def test_cpp_mirror(self):
        content = (ROOT / "source/extensions/LivingWorld/ExpandedTransportCatalog.h").read_text(encoding="utf-8")
        rows = re.findall(r'^\s*\{"([^"]+)", "([^"]+)", "([^"]+)", (\d+)\},$', content, re.MULTILINE)
        self.assertEqual(rows, [(e["key"], e["label"], e["kind"], str(e["donor"])) for e in self.entries])

    def test_attribution(self):
        notice = (ROOT / "tools/modern_vehicles/vehiclesdb/ATTRIBUTION.md").read_text(encoding="utf-8")
        self.assertIn("VehiclesDB", notice)
        self.assertTrue((ROOT / "tools/modern_vehicles/vehiclesdb/LICENSE").is_file())
