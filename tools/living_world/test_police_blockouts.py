import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

class Blockouts(unittest.TestCase):
    def test_generation(self):
        with tempfile.TemporaryDirectory() as tmp:
            out=Path(tmp)/"stations"
            subprocess.run([sys.executable,str(Path(__file__).with_name("generate_police_blockouts.py")),str(out)],check=True)
            data=json.loads((out/"manifest.json").read_text())
            self.assertEqual(len(data),30)
            self.assertEqual(sum(len(s["rooms"]) for s in data),624)
            self.assertTrue((out/"station.mtl").is_file())
            for station in data:
                n=0
                for line in (out/station["mesh"]).read_text().splitlines():
                    if line.startswith("v "): n+=1
                    if line.startswith("f "):
                        self.assertTrue(all(1<=int(i)<=n for i in line.split()[1:]))
                self.assertGreater(n,0)
                ids=[o["id"] for room in station["rooms"] for o in room["objects"]]
                self.assertEqual(len(ids),len(set(ids)))
if __name__=="__main__":
    unittest.main()
