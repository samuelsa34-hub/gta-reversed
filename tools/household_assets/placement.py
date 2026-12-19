"""Validate house placements and optionally emit experimental GTA SA text IDE/IPL.

Never writes to the game. Explicit model mapping and used-ID inventory required
for export; collision/streaming/engine compatibility still require manual testing.
"""
import argparse
import json
import math
from pathlib import Path
import re
from generate import catalog

NAME=re.compile(r"^[A-Za-z][A-Za-z0-9_]{0,19}$")

def integer(value, low, high, field):
    if type(value) is not int or not low<=value<=high:
        raise ValueError(f"Invalid {field}: {value!r}")
    return value

def number(value, low, high, field):
    if type(value) not in (int,float) or not math.isfinite(value) or not low<=value<=high:
        raise ValueError(f"Invalid {field}: {value!r}")
    return float(value)

def xyz(value, limit, field):
    if not isinstance(value,list) or len(value)!=3:
        raise ValueError(f"Invalid {field}")
    return [number(x,-limit,limit,field) for x in value]

def validate(plan):
    kinds=catalog()
    if type(plan.get("schema")) is not int or plan["schema"]!=1:
        raise ValueError("Unsupported plan schema")
    origin=xyz(plan["origin"],20000,"origin")
    area=integer(plan["area"],0,255,"area")
    heading=number(plan.get("heading_deg",0),-360,360,"heading")
    raw=plan["objects"]
    if not isinstance(raw,list) or not 1<=len(raw)<=256:
        raise ValueError("Expected 1..256 objects")
    ids=set()
    result=[]
    angle=math.radians(heading)
    for obj in raw:
        ident=integer(obj["id"],1,100000,"instance id")
        kind=integer(obj["kind"],0,len(kinds)-1,"kind")
        station=integer(obj["station"],1,10000,"station")
        if ident in ids: raise ValueError("Duplicate instance id")
        ids.add(ident)
        x,y,z=xyz(obj["offset"],120,"offset")
        if x*x+y*y>120**2 or abs(z)>25: raise ValueError("Outside house envelope")
        yaw=number(obj.get("yaw_deg",0),-360,360,"yaw")
        world=[origin[0]+x*math.cos(angle)-y*math.sin(angle),
               origin[1]+x*math.sin(angle)+y*math.cos(angle),origin[2]+z]
        if any(abs(v)>20000 for v in world): raise ValueError("World coordinates out of bounds")
        if any(sum((a-b)**2 for a,b in zip(world,p["position"]))<0.0001 for p in result):
            raise ValueError("Coincident object origins")
        result.append({"id":ident,"kind":kind,"name":kinds[kind][1],"station":station,
                       "area":area,"position":world,"yaw_deg":(heading+yaw)%360,
                       "pet_placeholder":"Pet" in kinds[kind][2].split("|")})
    return result

def render_files(placements,mapping,used_ids):
    if not isinstance(used_ids,list): raise ValueError("Used IDs must be an array")
    used={integer(x,0,65535,"existing model id") for x in used_ids}
    if not used: raise ValueError("Provide non-empty complete ID inventory of the target installation")
    if not isinstance(mapping,dict): raise ValueError("Mapping must be an object")
    models={}
    names=set()
    for p in placements:
        if p["pet_placeholder"]: raise ValueError("Pets require ped rigs/runtime, not static IDE/IPL")
        key=str(p["kind"])
        if key in models: continue
        row=mapping[key]
        mid=integer(row["model_id"],0,65535,"model id")
        name,txd=row["model"],row["txd"]
        if not isinstance(name,str) or not NAME.fullmatch(name) or not isinstance(txd,str) or not NAME.fullmatch(txd):
            raise ValueError("Unsafe model/texture name")
        if mid in used or name.lower() in names: raise ValueError("Duplicate or occupied model ID/name")
        used.add(mid); names.add(name.lower())
        distance=number(row.get("draw_distance",60),1,300,"draw distance")
        models[key]=(mid,name,txd,distance)
    ide=["objs"]
    for mid,name,txd,distance in models.values():
        ide.append(f"{mid}, {name}, {txd}, 1, {distance:.3f}, 0")
    ide.append("end")
    ipl=["inst"]
    for p in placements:
        mid,name,_,_=models[str(p["kind"])]
        x,y,z=p["position"]
        # GTA SA text IPL quaternion convention must be checked in-game.
        half=math.radians(p["yaw_deg"])/2
        ipl.append(f"{mid}, {name}, {p['area']}, {x:.5f}, {y:.5f}, {z:.5f}, 0, 0, {math.sin(half):.8f}, {math.cos(half):.8f}, -1")
    ipl.append("end")
    return "\n".join(ide)+"\n","\n".join(ipl)+"\n"

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--plan",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--mapping",type=Path)
    parser.add_argument("--used-ids",type=Path)
    args=parser.parse_args()
    if bool(args.mapping)!=bool(args.used_ids): parser.error("Provide both mapping and used IDs, or neither")
    placements=validate(json.loads(args.plan.read_text(encoding="utf-8")))
    files=None
    if args.mapping:
        files=render_files(placements,json.loads(args.mapping.read_text(encoding="utf-8")),
                           json.loads(args.used_ids.read_text(encoding="utf-8")))
    args.output.mkdir(parents=True,exist_ok=False)
    (args.output/"placement_review.json").write_text(json.dumps(placements,indent=2)+"\n",encoding="utf-8")
    if files:
        (args.output/"household.ide").write_text(files[0],encoding="ascii")
        (args.output/"household.ipl").write_text(files[1],encoding="ascii")
    print(f"Validated {len(placements)} placement records; no game files modified.")

if __name__=="__main__":
    main()
