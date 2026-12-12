import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"tools/facility_art"))
from facility_export_core import (ROOMS, prepare, png_atlas, uv_center, read_room,
                                  rw_header, collision_header)

class FacilityExportTests(unittest.TestCase):
    def setUp(self):
        self.art=ROOT/"assets/facilities/visual_v2"

    def test_room_scope_and_manifest(self):
        colors,rooms=prepare(self.art)
        self.assertEqual(len(rooms),9)
        self.assertEqual(len(colors),19)
        self.assertEqual([r["name"] for r in rooms],list(ROOMS))
        self.assertEqual(sum(len(r["faces"]) for r in rooms),4124)
        self.assertEqual(prepare(self.art,["clinic"])[1][0]["model"],"lwfr04")
        with self.assertRaises(ValueError):
            prepare(self.art,["ocean_crown"])

    def test_atlas_bytes_and_uv(self):
        colors,rooms=prepare(self.art)
        png=png_atlas(colors)
        self.assertEqual(png[:8],b"\x89PNG\r\n\x1a\n")
        i=8
        chunks={}
        while i<len(png):
            n,tag=struct.unpack_from(">I4s",png,i)
            data=png[i+8:i+8+n]
            self.assertEqual(zlib.crc32(tag+data)&0xffffffff,struct.unpack_from(">I",png,i+8+n)[0])
            chunks[tag]=data
            i+=n+12
        self.assertEqual(struct.unpack_from(">II",chunks[b"IHDR"]),(128,128))
        pixels=zlib.decompress(chunks[b"IDAT"])
        for name,rgb in colors.items():
            u,v=uv_center(colors,name)
            x,y=int(u*128),int((1-v)*128)
            pos=y*385+1+x*3
            self.assertEqual(tuple(pixels[pos:pos+3]),rgb)

    def test_reject_bad_face_and_material(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"bad.obj"
            for face in ("f 1 2 4","f 1 1 2"):
                p.write_text("v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl a\n"+face+"\n")
                with self.assertRaises(ValueError):
                    read_room(p,{"a":(0,0,0)})
            p.write_text("usemtl missing\n")
            with self.assertRaises(ValueError):
                read_room(p,{"a":(0,0,0)})

    def test_outer_header_guards(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"draft.dff"
            p.write_bytes(struct.pack("<III",0x10,4,0x36003)+b"test")
            self.assertEqual(rw_header(p,0x10)["sha256"],hashlib.sha256(p.read_bytes()).hexdigest())
            with self.assertRaises(ValueError):
                rw_header(p,0x16)
            p.write_bytes(struct.pack("<4sI22sH",b"COL3",24,b"lwfr01",0))
            self.assertEqual(collision_header(p,"lwfr01")["bytes"],32)
            with self.assertRaises(ValueError):
                collision_header(p,"lwfr02")
            p.write_bytes(p.read_bytes()+b"x")
            with self.assertRaises(ValueError):
                collision_header(p,"lwfr01")

if __name__=="__main__":
    unittest.main()
