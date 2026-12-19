"""Generate original, local-coordinate architectural blockouts; no game assets required."""
import argparse
import json
from pathlib import Path

SITES = [
("Pershing Square","HQ"),("Ganton","Local"),("Idlewood","Local"),("Vinewood","Municipal"),("Market","Municipal"),("Santa Maria","Marine"),("Airport LS","Air"),("East Beach","Local"),("Commerce","Special"),("Verdant Bluffs","Local"),("Doherty","HQ"),("Garcia","Local"),("Chinatown","Local"),("Queens","Municipal"),("Esplanade","Marine"),("Easter Bay","Air"),("Ocean Flats","Local"),("Financial","Municipal"),("The Strip","HQ"),("Old Venturas","Municipal"),("Redsands","Local"),("Prickle Pine","Local"),("Airport LV","Air"),("Industrial","Special"),("Dillimore","Local"),("Palomino Creek","Local"),("Angel Pine","Local"),("Fort Carson","Municipal"),("Bayside","Marine"),("El Quebrados","Local")]
FLOORS = dict(Local=1,Municipal=3,HQ=7,Special=3,Air=2,Marine=2)
class Mesh:
    def __init__(self):
        self.lines=["mtllib station.mtl"]; self.n=0
    def box(self,name,x,y,z,w,d,h):
        self.lines.append("o "+name)
        material = "floor" if name.startswith("slab") else "wall" if any(name.endswith(t) for t in ("_side","_outer","_front_a","_front_b","_lintel")) else "light" if name.endswith("_light") else "wood" if name.endswith("_door") else "furniture"
        self.lines.append("usemtl "+material)
        for a,b,c in [(0,0,0),(w,0,0),(w,d,0),(0,d,0),(0,0,h),(w,0,h),(w,d,h),(0,d,h)]:
            self.lines.append(f"v {x+a:.3f} {y+b:.3f} {z+c:.3f}")
        for face in [(1,4,3,2),(5,6,7,8),(1,2,6,5),(2,3,7,6),(3,4,8,7),(4,1,5,8)]:
            self.lines.append("f "+" ".join(str(self.n+i) for i in face))
        self.n+=8

ROOMS = ("reception","office","breakroom","meeting","locker","washroom","records","clinic","workshop","dispatch")
FURNITURE = {
    "reception": [("counter",.5,.7,1.8,.65,1.1),("bench",.5,2.1,1.6,.55,.48)],
    "office": [("desk",.5,.7,1.4,.7,.75),("chair",.8,1.6,.5,.5,.48),("cabinet",.5,2.6,.8,.45,1.8)],
    "breakroom": [("table",.5,.7,1.4,.8,.75),("sofa",.5,2.2,1.8,.7,.8),("fridge",2.5,.5,.65,.65,1.8)],
    "meeting": [("table",.6,1,2.2,1,.75),("chair",.7,2.2,.5,.5,.48),("chair",2,2.2,.5,.5,.48)],
    "locker": [("cabinet",.5,.5,1.8,.5,1.9),("bench",.5,2,1.5,.5,.48)],
    "washroom": [("sink",.5,.5,.7,.55,.85),("toilet",.5,2,.5,.7,.45)],
    "records": [("cabinet",.5,.5,2,.5,1.9),("cabinet",.5,2,2,.5,1.9)],
    "clinic": [("bed",.5,.5,1,2,.65),("cabinet",2,.5,.7,.5,1.5)],
    "workshop": [("workbench",.5,.5,2,.7,.9),("cabinet",.5,2,.8,.5,1.8)],
    "dispatch": [("desk",.5,.5,2,.7,.75),("screen",.7,.6,.7,.15,.45),("chair",.8,1.5,.5,.5,.48)],
}
def furniture_mesh(m, tag, name, x,y,z,w,d,h):
    def part(label,a,b,c,u,v,t):
        m.box(tag+"_"+label,x+a*w,y+b*d,z+c*h,u*w,v*d,t*h)
    if name in ("desk","table","workbench","bench"):
        part("top",0,0,.84,1,1,.16)
        for i,a in enumerate((.05,.85)):
            for j,b in enumerate((.05,.85)):
                part(f"leg{i}{j}",a,b,0,.1,.1,.84)
    elif name=="chair":
        part("seat",0,0,.78,1,1,.22)
        for i,a in enumerate((.06,.82)):
            for j,b in enumerate((.06,.82)):
                part(f"leg{i}{j}",a,b,0,.12,.12,.78)
        m.box(tag+"_back",x,y+d*.86,z+h,w,d*.14,.42)
    elif name in ("cabinet","fridge","counter"):
        part("body",0,.06,0,1,.94,1)
        for i in range(2):
            part(f"panel{i}",.025+i*.49,0,.04,.46,.06,.92)
            part(f"handle{i}",.39+i*.12,-.035,.48,.035,.035,.12)
    elif name=="sofa":
        part("base",0,0,0,1,1,.35)
        part("seat",.12,.08,.35,.76,.72,.23)
        part("back",0,.8,.35,1,.2,.65)
        for i,a in enumerate((0,.88)):
            part(f"arm{i}",a,0,.35,.12,.8,.42)
    elif name=="bed":
        part("frame",0,0,0,1,1,.65)
        part("mattress",.04,.04,.65,.92,.92,.35)
        part("pillow",.18,.72,1,.64,.2,.12)
    elif name=="screen":
        part("foot",.25,.1,0,.5,.8,.12)
        part("stand",.45,.4,.12,.1,.2,.3)
        part("display",0,.3,.42,1,.4,.58)
    else:
        m.box(tag+"_proxy",x,y,z,w,d,h)

def furnish(m, room, role, x,y,z):
    room["role"]=role
    room["objects"]=[]
    for i,(name,dx,dy,w,d,h) in enumerate(FURNITURE[role]):
        oid=room["id"]+"_obj"+str(i)
        lift=.75 if name=="screen" else 0
        furniture_mesh(m,oid,name,x+dx,y+dy,z+lift,w,d,h)
        room["objects"].append(dict(id=oid,kind=name,position=[x+dx,y+dy,z+lift],size=[w,d,h],status="low_poly" if name not in ("sink","toilet") else "proxy"))
    
def build(site,kind):
    m=Mesh(); rooms=[]; width=4.5+(site%5)*.4; depth=5+(site%3)*.5
    cols=3 if kind=="Local" else 4 if kind in ("Air","Marine") else 5
    length=cols*width; span=2*depth+3
    for floor in range(FLOORS[kind]):
        z=floor*3.6
        m.box(f"slab_{floor}",0,0,z,length,span,.2)
        for side in range(2):
            y=0 if side==0 else depth+3
            for col in range(cols):
                x=col*width; tag=f"f{floor}_s{side}_r{col}"
                rooms.append(dict(id=tag,floor=floor,bounds=[x,y,z+.2,width,depth,3.2],door=[x+width/2,depth if side==0 else y,z+.2]))
                m.box(tag+"_side",x,y,z+.2,.12,depth,3.2)
                outer=0 if side==0 else span-.12
                m.box(tag+"_outer",x,outer,z+.2,width,.12,3.2)
                inner=depth-.12 if side==0 else y
                gap=1.2; half=(width-gap)/2
                m.box(tag+"_front_a",x,inner,z+.2,half,.12,3.2)
                m.box(tag+"_front_b",x+half+gap,inner,z+.2,half,.12,3.2)
                m.box(tag+"_lintel",x+half,inner,z+2.4,gap,.12,1)
                role=ROOMS[(floor*3+side*cols+col+site-1)%len(ROOMS)]
                if floor==0 and side==0 and col==0: role="reception"
                furnish(m,rooms[-1],role,x,y,z+.2)
                m.box(tag+"_light",x+width/2-.6,y+depth/2-.15,z+3.3,1.2,.3,.08)
                # Door leaf is parked open along the corridor-facing wall; static preview only.
                m.box(tag+"_door",x+half,inner+(.13 if side==0 else -.95),z+.2,.06,.82,2.1)
            m.box(f"end_{floor}_{side}",length-.12,y,z+.2,.12,depth,3.2)
    # External circulation annex: avoids cutting through furnished rooms.
    links=[]
    if FLOORS[kind]>1:
        for floor in range(FLOORS[kind]):
            z=floor*3.6+.2
            m.box(f"landing_{floor}",length,depth,z-.2,2,3,.2)
            m.box(f"lift_landing_{floor}",length+2,depth+1.6,z-.2,2,1.4,.2)
            links.append(dict(floor=floor,landing=[length+1,depth+1.5,z],
                              elevator=[length+3,depth+2.3,z]))
            if floor+1<FLOORS[kind]:
                # Alternating switchback flights with 20 risers per storey.
                for step in range(20):
                    lane=step//10
                    j=step%10
                    sx=length+2+(j if lane==0 else 9-j)*.30
                    sy=depth-1.6+lane*1.6
                    m.box(f"stair_{floor}_{step}",sx,sy,z+step*.18,.30,1.5,.18)
                m.box(f"turn_{floor}",length+5,depth-1.6,z+1.62,1.2,3.1,.18)
        # Shaft marker, not a moving cabin.
        m.box("lift_shaft_back",length+4,depth+1.6,0,.12,1.4,FLOORS[kind]*3.6)
    return m,rooms,links

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=False)
    (args.output/"station.mtl").write_text("newmtl floor\nKd 0.38 0.40 0.43\nnewmtl wall\nKd 0.78 0.80 0.82\nnewmtl furniture\nKd 0.25 0.30 0.35\nnewmtl wood\nKd 0.48 0.32 0.19\nnewmtl light\nKd 0.95 0.95 0.90\nKe 0.8 0.8 0.7\n",encoding="utf-8")
    manifest=[]
    for i,(name,kind) in enumerate(SITES,1):
        mesh,rooms,links=build(i,kind)
        file=f"station_{i:02}.obj"
        (args.output/file).write_text("\n".join(mesh.lines)+"\n",encoding="utf-8")
        manifest.append(dict(id=i,name=name,kind=kind,mesh=file,rooms=rooms,circulation=links,axis="Z up",units="metres",status="blockout"))
    (args.output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
if __name__=="__main__":
    main()
