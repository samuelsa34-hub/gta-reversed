import json
import math
from pathlib import Path
import tempfile
import unittest
import generate
import placement

class AssetTests(unittest.TestCase):
    def test_all_catalog_meshes(self):
        rows=generate.catalog()
        self.assertEqual(len(rows),84)
        with tempfile.TemporaryDirectory() as tmp:
            out=Path(tmp)/"models"
            manifest=generate.generate(out)
            self.assertEqual(len(manifest),len(rows))
            for i, item in enumerate(manifest):
                self.assertEqual(item["kind"],i)
                self.assertIsNone(item["runtime_model_id"])
                lo,hi=item["bounds_m"]
                self.assertTrue(all(math.isfinite(x) for x in lo+hi))
                self.assertTrue(all(a<b for a,b in zip(lo,hi)))
                lines=(out/item["source"]).read_text().splitlines()
                count=sum(line.startswith("v ") for line in lines)
                faces=[line for line in lines if line.startswith("f ")]
                self.assertGreater(count,0)
                self.assertGreater(len(faces),0)
                for face in faces:
                    indices=[int(word.split("/")[0]) for word in face.split()[1:]]
                    self.assertEqual(len(indices),3)
                    self.assertTrue(all(1<=n<=count for n in indices))
            for mat in generate.COLORS:
                self.assertTrue((out/(mat+".png")).read_bytes().startswith(b"\x89PNG\r\n\x1a\n"))
            with self.assertRaises(FileExistsError): generate.generate(out)

    def test_plan_and_rotation(self):
        plan={"schema":1,"origin":[100,200,10],"area":3,"heading_deg":90,
              "objects":[{"id":1,"kind":0,"station":1,"offset":[2,0,1]}]}
        row=placement.validate(plan)[0]
        self.assertAlmostEqual(row["position"][0],100)
        self.assertAlmostEqual(row["position"][1],202)
        self.assertEqual(row["position"][2],11)
        mapping={"0":{"model_id":19000,"model":"hh000","txd":"hh000"}}
        ide,ipl=placement.render_files([row],mapping,[1000])
        self.assertIn("19000, hh000, hh000",ide)
        self.assertIn("19000, hh000, 3, 100.00000, 202.00000, 11.00000",ipl)
        with self.assertRaises(ValueError): placement.render_files([row],mapping,[19000])
        with self.assertRaises(ValueError): placement.render_files([row],mapping,[])
        plan["objects"].append(dict(plan["objects"][0]))
        with self.assertRaises(ValueError): placement.validate(plan)
        plan["objects"].pop()
        plan["objects"][0]["offset"]=[121,0,0]
        with self.assertRaises(ValueError): placement.validate(plan)
        plan["objects"][0]["offset"]=[0,0,float("nan")]
        with self.assertRaises(ValueError): placement.validate(plan)

    def test_example_and_pets(self):
        plan=json.loads(Path(__file__).with_name("example_plan.json").read_text())
        rows=placement.validate(plan)
        self.assertEqual(len(rows),6)
        self.assertEqual(sum(r["pet_placeholder"] for r in rows),2)
        with self.assertRaises(ValueError):
            placement.render_files([r for r in rows if r["pet_placeholder"]],{},[1000])

if __name__=="__main__":
    unittest.main()
