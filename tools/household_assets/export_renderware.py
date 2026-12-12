"""Run in a fresh background Blender 4.x+ with DragonFF enabled.

blender --background --python-exit-code 1 --python tools/household_assets/export_renderware.py -- --source household-source --output rw-draft
Experimental static props only; no install, no ped models, no IFP.
"""
import argparse
import json
from pathlib import Path
import struct
import sys
import bpy

def require_finished(result, path):
    if "FINISHED" not in result or not path.is_file() or path.stat().st_size<12:
        raise RuntimeError(f"Exporter did not create {path.name}")

def rw_header(path, expected):
    with path.open("rb") as f:
        kind,length,version=struct.unpack("<III",f.read(12))
    if kind!=expected or length==0 or length+12>path.stat().st_size:
        raise RuntimeError(f"Invalid outer RenderWare chunk: {path.name}")
    return {"chunk":kind,"payload":length,"version":version}

def clear_scene():
    # Only allowed in a newly opened, unsaved background session.
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj,do_unlink=True)
    for col in list(bpy.data.collections):
        bpy.data.collections.remove(col)
    for mesh in list(bpy.data.meshes):
        if mesh.users==0: bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        if mat.users==0: bpy.data.materials.remove(mat)
    for img in list(bpy.data.images):
        if img.users==0 and img.type=="IMAGE": bpy.data.images.remove(img)

def export_one(source,output,row):
    slug=f"hh{row['kind']:03d}"
    if row["source"]!=slug+".obj": raise ValueError("Unexpected manifest source filename")
    clear_scene()
    bpy.ops.wm.obj_import(filepath=str(source/row["source"]),forward_axis="Y",up_axis="Z")
    objects=[o for o in bpy.context.scene.objects if o.type=="MESH"]
    if len(objects)!=1: raise RuntimeError(f"Expected single source mesh: {slug}")
    obj=objects[0]
    collection=bpy.data.collections.new(slug)
    bpy.context.scene.collection.children.link(collection)
    for old in list(obj.users_collection): old.objects.unlink(obj)
    collection.objects.link(obj)
    obj.name=slug
    obj.dff.type="OBJ"
    bpy.context.view_layer.objects.active=obj
    obj.select_set(True)
    # Force texture names to match the local PNG swatch basenames.
    for mat in obj.data.materials:
        if not mat or not mat.use_nodes: continue
        for node in mat.node_tree.nodes:
            if node.type=="TEX_IMAGE" and node.image and node.image.filepath:
                node.image.name=Path(node.image.filepath).stem

    dff=output/(slug+".dff")
    require_finished(bpy.ops.export_dff.scene(filepath=str(dff),export_version="0x36003",
        only_selected=True,mass_export=False,export_coll=False),dff)
    txd=output/(slug+".txd")
    require_finished(bpy.ops.scene.dragonff_txd_export(filepath=str(txd),
        only_used_textures=True,mass_export=False),txd)

    # Static draft collision, copy of original triangles (not a walkability proof).
    # Avoid a single enclosing box for chairs, tables or hollow objects.
    collision=obj.copy()
    collision.data=obj.data.copy()
    collection.objects.link(collision)
    collision.name=slug+"_col"
    collision.dff.type="COL"
    obj.select_set(False)
    collision.select_set(True)
    bpy.context.view_layer.objects.active=collision
    # Default GTA collision surface, independent of decorative materials.
    collision.data.materials.clear()
    material=bpy.data.materials.new(slug+"_collision")
    collision.data.materials.append(material)
    for face in collision.data.polygons: face.material_index=0
    col=output/(slug+".col")
    require_finished(bpy.ops.export_col.scene(filepath=str(col),export_version="3",
        only_selected=True,use_active_collection=False,apply_transformations=True,
        export_face_groups=False,clean_mesh=True),col)
    with col.open("rb") as f:
        if f.read(4)!=b"COL3": raise RuntimeError("Expected COL3 signature")
    return {"kind":row["kind"],"model":slug,"dff":rw_header(dff,0x10),
            "txd":rw_header(txd,0x16),"col":"COL3","status":"outer headers only; not game validated"}

def main():
    if not bpy.app.background or bpy.data.filepath:
        raise RuntimeError("Run in a fresh unsaved background Blender process, never an open project")
    if "--" not in sys.argv: raise RuntimeError("Pass arguments after --")
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--kind",type=int,action="append",help="Optional repeatable catalog ID for smoke testing")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    for op in (bpy.ops.export_dff.scene,bpy.ops.scene.dragonff_txd_export,bpy.ops.export_col.scene):
        try: op.get_rna_type()
        except (RuntimeError,AttributeError) as e:
            raise RuntimeError("Enable a DragonFF release with DFF, TXD and COL export before running") from e
    source=args.source.resolve()
    rows=json.loads((source/"manifest.json").read_text(encoding="utf-8"))["models"]
    selected=set(args.kind) if args.kind else {row["kind"] for row in rows}
    if not selected.issubset({row["kind"] for row in rows}): raise ValueError("Unknown catalog kind")
    # These require real articulated rigs, water/hinge/glass-specific metadata
    # and collision design, so do not export them as generic static props.
    excluded={"Dog","Cat","Pool","Window / glass","Entry door","Garage door","Gate"}
    output=args.output.resolve()
    output.mkdir(parents=True,exist_ok=False)
    report=[]
    for row in rows:
        if row["kind"] not in selected: continue
        if row["name"] in excluded:
            report.append({"kind":row["kind"],"status":"skipped: special runtime/geometry required"})
            continue
        report.append(export_one(source,output,row))
    (output/"export_report.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print("Draft export complete. Header checks do not prove GTA compatibility.")

if __name__=="__main__":
    main()
