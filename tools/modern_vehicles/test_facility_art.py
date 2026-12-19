"""Verify original facility art, not native GTA placement or collision."""
import json
import math
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "assets" / "facilities" / "visual_v2"

class FacilityArtTests(unittest.TestCase):
    def setUp(self):
        self.scenes = json.loads((ART / "manifest.json").read_text())["scenes"]

    def test_geometry_and_materials(self):
        self.assertEqual(len(self.scenes), 15)
        self.assertEqual(len({s["file"] for s in self.scenes}), 15)
        names = {l.split()[1] for l in (ART / "facility_v2.mtl").read_text().splitlines()
                 if l.startswith("newmtl ")}
        total = 0
        for scene in self.scenes:
            lines = (ART / scene["file"]).read_text().splitlines()
            vertices = [tuple(map(float, l.split()[1:])) for l in lines if l.startswith("v ")]
            faces = [tuple(map(int, l.split()[1:])) for l in lines if l.startswith("f ")]
            groups = [l for l in lines if l.startswith("g ")]
            self.assertEqual(len(vertices), scene["vertices"])
            self.assertEqual(len(faces), scene["triangles"])
            self.assertEqual(len(groups), scene["groups"])
            self.assertTrue(all(len(v) == 3 and all(map(math.isfinite, v)) for v in vertices))
            self.assertEqual([[min(v[i] for v in vertices), max(v[i] for v in vertices)]
                              for i in range(3)], scene["bounds"])
            for f in faces:
                self.assertEqual(len(set(f)), 3)
                self.assertTrue(all(1 <= i <= len(vertices) for i in f))
                a,b,c = (vertices[i-1] for i in f)
                u = [b[i]-a[i] for i in range(3)]
                w = [c[i]-a[i] for i in range(3)]
                self.assertTrue(any(abs(x) >= 1e-8 for x in
                                    (u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0])))
            self.assertTrue(all(l.split()[1] in names for l in lines if l.startswith("usemtl ")))
            self.assertIn("mtllib facility_v2.mtl", lines)
            total += len(faces)
        self.assertEqual(total, 9944)

    @unittest.skipUnless(shutil.which("node"), "Node.js required to regenerate source art")
    def test_reproducible_art(self):
        with tempfile.TemporaryDirectory() as tmp:
            subprocess.run(["node", str(ROOT / "tools/facility_art/generate_facility_art.mjs"), tmp],
                           check=True)
            for name in ["manifest.json", "facility_v2.mtl", *(s["file"] for s in self.scenes)]:
                self.assertEqual((Path(tmp) / name).read_bytes(), (ART / name).read_bytes(), name)

if __name__ == "__main__":
    unittest.main()
