"""Generate original, local-coordinate architectural blockouts; no game assets required."""
import argparse
import json
from pathlib import Path

SITES = [
("Pershing Square","HQ"),("Ganton","Local"),("Idlewood","Local"),("Vinewood","Municipal"),("Market","Municipal"),("Santa Maria","Marine"),("Airport LS","Air"),("East Beach","Local"),("Commerce","Special"),("Verdant Bluffs","Local"),("Doherty","HQ"),("Garcia","Local"),("Chinatown","Local"),("Queens","Municipal"),("Esplanade","Marine"),("Easter Bay","Air"),("Ocean Flats","Local"),("Financial","Municipal"),("The Strip","HQ"),("Old Venturas","Municipal"),("Redsands","Local"),("Prickle Pine","Local"),("Airport LV","Air"),("Industrial","Special"),("Dillimore","Local"),("Palomino Creek","Local"),("Angel Pine","Local"),("Fort Carson","Municipal"),("Bayside","Marine"),("El Quebrados","Local")]
FLOORS = dict(Local=1,Municipal=3,HQ=7,Special=3,Air=2,Marine=2)
class Mesh:
    def __init__(self):
        self.lines=[]; self.n=0
    def box(self,name,x,y,z,w,d,h):
        self.lines.append("o "+name)
        for a,b,c in [(0,0,0),(w,0,0),(w,d,0),(0,d,0),(0,0,h),(w,0,h),(w,d,h),(0,d,h)]:
            self.lines.append(f"v {x+a:.3f} {y+b:.3f} {z+c:.3f}")
        for face in [(1,4,3,2),(5,6,7,8),(1,2,6,5),(2,3,7,6),(3,4,8,7),(4,1,5,8)]:
            self.lines.append("f "+" ".join(str(self.n+i) for i in face))
        self.n+=8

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
                m.box(tag+"_desk",x+.5,y+1,z+.2,1.4,.7,.75)
            m.box(f"end_{floor}_{side}",length-.12,y,z+.2,.12,depth,3.2)
    return m,rooms

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=False)
    manifest=[]
    for i,(name,kind) in enumerate(SITES,1):
        mesh,rooms=build(i,kind)
        file=f"station_{i:02}.obj"
        (args.output/file).write_text("\n".join(mesh.lines)+"\n",encoding="utf-8")
        manifest.append(dict(id=i,name=name,kind=kind,mesh=file,rooms=rooms,axis="Z up",units="metres",status="blockout"))
    (args.output/"manifest.json").write_text(json.dumps(manifest,indent=2),encoding="utf-8")
if __name__=="__main__":
    main()
