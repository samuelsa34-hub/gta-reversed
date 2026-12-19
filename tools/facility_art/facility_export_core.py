"""Prepare and validate the original fictional facility room art.

Only static modular cutaways are eligible. No installation, model ID allocation,
physical ship, aircraft or actual facility placement.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import zlib

ROOMS = ("lounge", "quarters", "canteen", "clinic", "workshop", "hangar",
         "briefing", "simulator", "recreation")
MAX_VERTICES = 4096
MAX_FACES = 4096
TILE = 16
COLORS_PER_ROW = 8
ATLAS_SIZE = 128

def palette(path):
    colors = {}
    name = None
    for line in path.read_text(encoding="utf-8").splitlines():
        p = line.split()
        if not p:
            continue
        if p[0] == "newmtl":
            if len(p) != 2 or not re.fullmatch(r"[a-z_]+", p[1]) or p[1] in colors:
                raise ValueError("Invalid material name")
            name = p[1]
        elif p[0] == "Kd":
            if name is None or name in colors or len(p) != 4:
                raise ValueError("Invalid diffuse material")
            rgb = tuple(float(x) for x in p[1:])
            if not all(math.isfinite(x) and 0 <= x <= 1 for x in rgb):
                raise ValueError("Invalid diffuse color")
            colors[name] = tuple(round(x*255) for x in rgb)
    if not 0 < len(colors) <= 64:
        raise ValueError("Palette size outside atlas")
    return colors

def read_room(path, colors):
    vertices, faces, materials, groups = [], [], [], set()
    material = None
    for line in path.read_text(encoding="utf-8").splitlines():
        p = line.split()
        if not p or p[0].startswith("#"):
            continue
        if p[0] == "mtllib":
            if p != ["mtllib", "facility_v2.mtl"]:
                raise ValueError("Unexpected external material library")
        elif p[0] == "v":
            v = tuple(float(x) for x in p[1:])
            if len(v) != 3 or not all(math.isfinite(x) and abs(x) <= 50 for x in v):
                raise ValueError("Invalid vertex")
            vertices.append(v)
        elif p[0] == "g":
            if len(p) != 2 or p[1] in groups:
                raise ValueError("Invalid group")
            groups.add(p[1])
        elif p[0] == "usemtl":
            if len(p) != 2 or p[1] not in colors:
                raise ValueError("Unknown material")
            material = p[1]
        elif p[0] == "f":
            if len(p) != 4 or material is None:
                raise ValueError("Expected triangle and material")
            f = tuple(int(x)-1 for x in p[1:])
            if len(set(f)) != 3 or not all(0 <= i < len(vertices) for i in f):
                raise ValueError("Face index out of bounds")
            a,b,c = (vertices[i] for i in f)
            u = [b[i]-a[i] for i in range(3)]
            w = [c[i]-a[i] for i in range(3)]
            if max(map(abs, (u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]))) < 1e-8:
                raise ValueError("Degenerate triangle")
            faces.append(f)
            materials.append(material)
        else:
            raise ValueError("Unsupported OBJ record: " + p[0])
    if not 0 < len(vertices) <= MAX_VERTICES or not 0 < len(faces) <= MAX_FACES:
        raise ValueError("Room geometry outside budget")
    return vertices, faces, materials, groups

def prepare(source, selection=None):
    colors = palette(source / "facility_v2.mtl")
    rows = json.loads((source / "manifest.json").read_text(encoding="utf-8"))
    if rows.get("schema") != 1:
        raise ValueError("Unsupported art manifest")
    by_name = {}
    for row in rows["scenes"]:
        if row["name"] in by_name:
            raise ValueError("Duplicate scene")
        by_name[row["name"]] = row
    if not all("room_"+name in by_name for name in ROOMS):
        raise ValueError("Missing required room")
    chosen = set(ROOMS if selection is None else selection)
    if not chosen or not chosen.issubset(ROOMS):
        raise ValueError("Only named static rooms may be exported")
    result = []
    for index,name in enumerate(ROOMS,1):
        if name not in chosen:
            continue
        key = "room_"+name
        row = by_name[key]
        if row["file"] != key+".obj":
            raise ValueError("Unexpected scene filename")
        v,f,m,g = read_room(source / row["file"], colors)
        bounds = [[min(x[i] for x in v), max(x[i] for x in v)] for i in range(3)]
        if (len(v),len(f),len(g),bounds) != (row["vertices"],row["triangles"],row["groups"],row["bounds"]):
            raise ValueError("Manifest geometry mismatch: "+name)
        result.append({"name":name,"model":f"lwfr{index:02d}", "vertices":v,
                       "faces":f,"materials":m,"bounds":bounds})
    return colors,result

def png_atlas(colors):
    """Opaque RGB swatches; no external image libraries."""
    values = list(colors.values())
    def chunk(tag, payload):
        return struct.pack(">I",len(payload))+tag+payload+struct.pack(">I",zlib.crc32(tag+payload)&0xffffffff)
    rows = bytearray()
    for y in range(ATLAS_SIZE):
        rows.append(0)
        for x in range(ATLAS_SIZE):
            i = (y//TILE)*COLORS_PER_ROW+x//TILE
            rows.extend(values[i] if i < len(values) else (255,0,255))
    return (b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",ATLAS_SIZE,ATLAS_SIZE,8,2,0,0,0))
            +chunk(b"IDAT",zlib.compress(rows,9))+chunk(b"IEND",b""))

def uv_center(colors, name):
    index = list(colors).index(name)
    return ((index%COLORS_PER_ROW+.5)*TILE/ATLAS_SIZE,
            1-(index//COLORS_PER_ROW+.5)*TILE/ATLAS_SIZE)

def rw_header(path, kind):
    data = path.read_bytes()
    if len(data) < 12:
        raise ValueError("Truncated RenderWare file: "+path.name)
    actual,size,version = struct.unpack_from("<III",data)
    if actual != kind or not size or size+12 != len(data):
        raise ValueError("Invalid outer RenderWare chunk: "+path.name)
    return {"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest(),"version":version}

def collision_header(path, expected_model):
    data = path.read_bytes()
    if len(data) < 32 or data[:4] != b"COL3" or struct.unpack_from("<I",data,4)[0]+8 != len(data):
        raise ValueError("Invalid single COL3 chunk: "+path.name)
    model = data[8:30].split(b"\0",1)[0].decode("ascii")
    if model != expected_model:
        raise ValueError("COL3 model name mismatch: "+path.name)
    return {"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest(),"model":model}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source",type=Path,required=True)
    parser.add_argument("--room",choices=ROOMS,action="append")
    args = parser.parse_args()
    colors,rooms = prepare(args.source,args.room)
    print(json.dumps({"rooms":[{"name":r["name"],"model":r["model"],"vertices":len(r["vertices"]),
                                "triangles":len(r["faces"])} for r in rooms],
                      "palette":len(colors),"status":"source validated; not native export"},indent=2))

if __name__ == "__main__":
    main()
