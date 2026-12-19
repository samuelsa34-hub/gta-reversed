"""Generate original low-poly household prototype meshes and PNG material swatches.

No game files modified. OBJ/MTL/PNG are source assets, not GTA RenderWare binaries.
Coordinates are metres, Z up. Collision output is a bounding-box proxy only.
"""
import argparse
import json
import math
from pathlib import Path
import re
import struct
import zlib

CATALOG = Path(__file__).resolve().parents[2] / "source/extensions/LivingWorld/HouseholdState.h"
COLORS = {
    "wood": (110, 75, 52), "fabric": (185, 175, 160), "metal": (95, 105, 115),
    "black": (25, 30, 35), "white": (228, 230, 225), "glass": (120, 185, 205),
    "water": (45, 145, 190), "leaf": (49, 108, 65), "pet": (150, 100, 65),
    "food": (220, 135, 55),
}

def catalog(path=CATALOG):
    source = path.read_text(encoding="utf-8").split("inline constexpr Spec Catalog[] = {", 1)[1].split("};", 1)[0]
    rows = re.findall(r'^\s*\{"([^"]+)", "([^"]+)", ([A-Za-z|]+)\},\s*$', source, re.M)
    if not rows or len(rows) != source.count('{"'):
        raise ValueError("Catalog format changed; refusing partial generation")
    return rows

class Mesh:
    def __init__(self):
        self.vertices, self.faces = [], []

    def box(self, x, y, z, w, d, h, mat):
        i = len(self.vertices)
        self.vertices.extend((x+sx*w/2, y+sy*d/2, z+sz*h)
                             for sz in (0, 1) for sy in (-1, 1) for sx in (-1, 1))
        for f in ((0,2,3,1),(4,5,7,6),(0,1,5,4),(1,3,7,5),(3,2,6,7),(2,0,4,6)):
            self.faces.append((mat, tuple(i+j+1 for j in f)))

    def cylinder(self, x, y, z, r, h, mat, sides=12, rtop=None):
        i = len(self.vertices)
        rtop = r if rtop is None else rtop
        for height, radius in ((z,r),(z+h,rtop)):
            self.vertices.extend((x+radius*math.cos(2*math.pi*j/sides),
                                  y+radius*math.sin(2*math.pi*j/sides),height) for j in range(sides))
        self.faces.append((mat,tuple(i+j+1 for j in reversed(range(sides)))))
        self.faces.append((mat,tuple(i+sides+j+1 for j in range(sides))))
        for j in range(sides):
            k=(j+1)%sides
            self.faces.append((mat,(i+j+1,i+k+1,i+sides+k+1,i+sides+j+1)))

    def bounds(self):
        return [[round(min(v[a] for v in self.vertices),5) for a in range(3)],
                [round(max(v[a] for v in self.vertices),5) for a in range(3)]]

    def obj(self, name):
        lines = ["# Original procedural prototype; metres, Z up", "mtllib household.mtl", "o "+name]
        lines += ["v %.5f %.5f %.5f" % v for v in self.vertices]
        # Uniform material swatch UVs; future detailed texturing can replace them.
        lines += ["vt 0 0", "vt 1 0", "vt 1 1", "vt 0 1"]
        material=None
        for mat, indices in self.faces:
            if mat != material:
                lines.append("usemtl "+mat)
                material=mat
            # Triangulate convex primitive faces (fan); no n-gons in output.
            for j in range(1,len(indices)-1):
                lines.append("f %d/1 %d/2 %d/3" % (indices[0], indices[j], indices[j+1]))
        return "\n".join(lines)+"\n"

def build(name):
    m=Mesh()
    b=m.box
    c=m.cylinder
    n=name.lower()
    def legs(w,d,h):
        for x in (-w*.4,w*.4):
            for y in (-d*.4,d*.4):
                b(x,y,0,.07,.07,h,"wood")
    if n in ("sofa","armchair","cinema seat","dining chair","lounger","pet bed"):
        w={"sofa":2.4,"armchair":.9,"cinema seat":.85,"dining chair":.48,"lounger":.75,"pet bed":.65}[n]
        d=1.8 if n=="lounger" else .85 if n in ("sofa","armchair","cinema seat") else .55
        h=.12 if n=="pet bed" else .42
        legs(w,d,h*.6)
        b(0,0,h*.6,w,d,h*.4,"fabric")
        b(0,d*.42,h,w,.12,.10 if n=="pet bed" else .65,"fabric")
        if n in ("sofa","armchair","cinema seat","pet bed"):
            for x in (-w*.45,w*.45): b(x,0,h,w*.10,d,.25,"fabric")
    elif n in ("coffee table","dining table","desk","work bench"):
        w,d,h={"coffee table":(1.2,.65,.42),"dining table":(2.2,1.05,.75),"desk":(1.6,.75,.75),"work bench":(1.8,.65,.9)}[n]
        legs(w,d,h-.07); b(0,0,h-.07,w,d,.07,"wood")
    elif n=="bed":
        b(0,0,0,1.8,2.1,.28,"wood"); b(0,0,.28,1.76,2.05,.23,"fabric")
        b(0,.98,0,1.85,.10,1.05,"wood")
        for x in (-.43,.43): b(x,.65,.51,.65,.42,.12,"white")
    elif n in ("television","computer","mirror","picture frame","window / glass"):
        w,h={"television":(1.35,.76),"computer":(.55,.35),"mirror":(.65,1.1),"picture frame":(.55,.42),"window / glass":(1.6,1.4)}[n]
        b(0,0,0,w,.06,h,"black"); b(0,-.035,.04,w-.08,.012,h-.08,"glass")
        if n in ("television","computer"): b(0,0,-.08,w*.45,.25,.08,"metal")
    elif n in ("garage door","gate","entry door","curtains"):
        w,h={"garage door":(3,2.4),"gate":(3.2,1.8),"entry door":(.9,2.1),"curtains":(1.8,2.2)}[n]
        if n=="gate":
            for j in range(9): b((j-4)*w/8,0,0,.07,.07,h,"metal")
            for z in (.1,h-.12): b(0,0,z,w,.08,.08,"metal")
        else:
            b(0,0,0,w,.08,h,"fabric" if n=="curtains" else "wood")
            if n=="entry door": b(w*.35,-.06,1,.12,.1,.05,"metal")
    elif n in ("plate","glass","cup","bowl","food bowl","water bowl","vase","bottle","pan"):
        r,h={"plate":(.14,.025),"glass":(.045,.13),"cup":(.05,.085),"bowl":(.1,.065),
             "food bowl":(.13,.055),"water bowl":(.13,.055),"vase":(.095,.28),"bottle":(.045,.26),"pan":(.14,.045)}[n]
        mat="glass" if n in ("glass","vase","bottle") else "metal" if n=="pan" else "white"
        # Solid preview geometry, not hollow fluid simulation.
        c(0,0,0,r,h,mat,16,r*.8 if n=="bottle" else r)
        if n=="bottle": c(0,0,h,r*.4,.06,"metal")
        if n in ("cup","pan"): b(r+.045,0,h*.5,.10,.035,.025,mat)
    elif n in ("lamp","parasol"):
        h=2.2 if n=="parasol" else 1.35
        c(0,0,0,.20,.05,"metal"); c(0,0,.05,.025,h-.05,"metal")
        c(0,0,h-.20,.90 if n=="parasol" else .22,.20,"fabric",16,.12)
    elif n in ("dog","cat"):
        # Static placeholder only: no skeleton/rig/AI.
        scale=1 if n=="dog" else .55
        b(0,0,.25*scale,.30*scale,.65*scale,.30*scale,"pet")
        b(0,-.35*scale,.40*scale,.26*scale,.25*scale,.25*scale,"pet")
        b(0,-.50*scale,.42*scale,.16*scale,.16*scale,.12*scale,"black")
        for x in (-.105,.105):
            for y in (-.20,.20): b(x*scale,y*scale,0,.09*scale,.09*scale,.30*scale,"pet")
            b(x*scale,-.35*scale,.65*scale,.075*scale,.09*scale,.14*scale,"pet")
        b(0,.38*scale,.42*scale,.06*scale,.27*scale,.06*scale,"pet")
    elif n in ("pool","bath","shower","sink"):
        w,d,h={"pool":(5,9,.35),"bath":(.8,1.65,.55),"shower":(1,1,2.1),"sink":(.55,.45,.18)}[n]
        b(0,0,0,w,d,.06,"white")
        for x in (-w*.48,w*.48): b(x,0,.06,.04,d,h-.06,"glass" if n=="shower" else "white")
        for y in (-d*.48,d*.48): b(0,y,.06,w,.04,h-.06,"white")
        if n=="pool": b(0,0,.12,w*.92,d*.92,.035,"water")
    elif n in ("plant","fountain","toilet","ball","pet toy","food","smoke detector"):
        r,h,mat={"plant":(.20,.35,"wood"),"fountain":(.6,.25,"white"),"toilet":(.23,.43,"white"),
                 "ball":(.12,.22,"food"),"pet toy":(.09,.12,"food"),"food":(.10,.12,"food"),"smoke detector":(.07,.035,"white")}[n]
        c(0,0,0,r,h,mat)
        if n=="plant": c(0,0,h,.28,.65,"leaf",12,.08)
        if n=="fountain": c(0,0,h,r*.85,.04,"water"); c(0,0,h,.08,.8,"white")
        if n=="toilet": b(0,.24,.25,.36,.15,.55,"white")
    elif n in ("dumbbells","exercise bike","treadmill","barbecue"):
        if n=="dumbbells":
            b(0,0,.12,.36,.035,.035,"metal")
            for x in (-.16,.16): b(x,0,0,.10,.19,.25,"black")
        elif n=="treadmill":
            b(0,0,0,.75,1.6,.16,"black")
            for x in (-.33,.33): b(x,.55,.16,.07,.07,1.0,"metal")
            b(0,.55,1.10,.75,.20,.08,"black")
        elif n=="exercise bike":
            b(0,0,0,.65,1.1,.12,"metal"); b(0,0,.12,.08,.35,.72,"metal")
            b(0,.12,.84,.25,.25,.08,"black"); b(0,-.38,.12,.08,.08,.95,"metal")
            b(0,-.38,1.07,.55,.08,.06,"black")
        else:
            legs(1.0,.5,.75); b(0,0,.75,1,.5,.25,"metal"); b(0,0,1,1,.5,.07,"black")
    else:
        # Sized enclosure proxies for appliances, cabinets and accessories.
        dims={"refrigerator":(.8,.7,1.85),"freezer":(.9,.65,.9),"oven":(.6,.6,.6),
              "microwave":(.5,.4,.3),"coffee machine":(.28,.35,.38),"dishwasher":(.6,.6,.85),
              "cupboard":(.9,.45,1.2),"drawer":(.65,.45,.25),"bookshelf":(.9,.3,1.8),
              "wardrobe":(1.4,.6,2.1),"safe":(.5,.5,.6),"washing machine":(.6,.6,.85),
              "console":(.32,.23,.09),"speakers":(.24,.23,.42),"alarm clock":(.16,.10,.08),
              "medicine cabinet":(.5,.18,.65),"document drawer":(.45,.5,.7),"telephone":(.20,.18,.08),
              "projector":(.32,.25,.13),"toolbox":(.45,.24,.2),"vehicle cleaning kit":(.35,.25,.22),
              "alarm":(.2,.07,.20),"camera":(.16,.26,.12),"cleaning supplies":(.25,.2,.3),
              "air conditioner":(.85,.22,.28),"light switch":(.08,.02,.12),"trash bin":(.35,.35,.65),
              "storage box":(.5,.35,.3),"cutlery":(.035,.22,.012),"towel":(.32,.44,.05)}
        w,d,h=dims.get(n,(.3,.25,.3))
        mat="wood" if n in ("cupboard","drawer","bookshelf","wardrobe","document drawer") else "white" if n in ("refrigerator","freezer","dishwasher","washing machine","towel") else "metal"
        b(0,0,0,w,d,h,mat)
        if n not in ("towel","cutlery","light switch"): b(0,-d*.51,h*.2,w*.8,.02,h*.65,"black")
    return m

def png(rgb):
    def chunk(tag, data):
        return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data)&0xffffffff)
    raw=b"".join(b"\0"+bytes(rgb)*8 for _ in range(8))
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",8,8,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(raw))+chunk(b"IEND",b"")

def generate(output, rows=None):
    rows=catalog() if rows is None else rows
    output=Path(output)
    output.mkdir(parents=True,exist_ok=False)
    mtl=[]
    for name,rgb in COLORS.items():
        (output/(name+".png")).write_bytes(png(rgb))
        mtl.extend(["newmtl "+name,"Kd 1 1 1","map_Kd "+name+".png",""])
    (output/"household.mtl").write_text("\n".join(mtl),encoding="utf-8")
    manifest=[]
    for kind,(room,name,caps) in enumerate(rows):
        slug=f"hh{kind:03d}"
        mesh=build(name)
        (output/(slug+".obj")).write_text(mesh.obj(slug),encoding="utf-8")
        manifest.append({"kind":kind,"room":room,"name":name,"capabilities":caps.split("|"),
                         "source":slug+".obj","bounds_m":mesh.bounds(),"collision":"AABB proxy",
                         "runtime_model_id":None,"rigged":False,"provenance":"original procedural geometry; redistribution license not separately specified"})
    (output/"manifest.json").write_text(json.dumps({"schema":1,"units":"metres","up":"Z","models":manifest},indent=2)+"\n",encoding="utf-8")
    return manifest

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True,help="New directory; existing directories are never overwritten")
    args=parser.parse_args()
    print(f"Generated {len(generate(args.output))} source meshes; conversion to RenderWare still required.")
