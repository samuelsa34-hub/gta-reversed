"""Experimental static room export using Blender 4.x and DragonFF.

Run in a fresh background process; no files are installed in GTA.
"""
import argparse
import json
from pathlib import Path
import shutil
import sys
import bpy

sys.path.insert(0,str(Path(__file__).resolve().parent))
from facility_export_core import ROOMS, prepare, png_atlas, uv_center, rw_header, collision_header

def check_finished(result,path):
    if "FINISHED" not in result or not path.is_file():
        raise RuntimeError("Export did not create "+path.name)

def clear_scene():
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

def make_mesh(name, room, collection):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(room["vertices"],[],room["faces"])
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    collection.objects.link(obj)
    return obj

def select_only(obj):
    for old in bpy.context.selected_objects:
        old.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj

def export_room(room, colors, atlas, out):
    clear_scene()
    name=room["model"]
    col=bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(col)
    col.dff.auto_bounds=True
    obj=make_mesh(name,room,col)
    obj.dff.type="OBJ"
    mat=bpy.data.materials.new(name+"_mat")
    mat.diffuse_color=(1,1,1,1)
    mat.use_nodes=True
    shader=mat.node_tree.nodes.get("Principled BSDF")
    tex=mat.node_tree.nodes.new("ShaderNodeTexImage")
    tex.image=bpy.data.images.load(str(atlas),check_existing=False)
    tex.image.name="lwfratlas"
    mat.node_tree.links.new(tex.outputs["Color"],shader.inputs["Base Color"])
    obj.data.materials.append(mat)
    uv=obj.data.uv_layers.new(name="UVMap")
    for polygon,material in zip(obj.data.polygons,room["materials"]):
        center=uv_center(colors,material)
        for loop_index in polygon.loop_indices:
            uv.data[loop_index].uv=center
    select_only(obj)
    dff=out/(name+".dff")
    check_finished(bpy.ops.export_dff.scene(filepath=str(dff),export_version="0x36003",
        only_selected=True,mass_export=False,export_coll=False),dff)
    txd=out/(name+".txd")
    check_finished(bpy.ops.scene.dragonff_txd_export(filepath=str(txd),
        only_used_textures=True,mass_export=False),txd)
    # Draft triangle collision only, not a walkability or navigation proof.
    collision=make_mesh(name+"_col",room,col)
    collision.dff.type="COL"
    collision.data.materials.append(bpy.data.materials.new(name+"_surface"))
    select_only(collision)
    coll=out/(name+".col")
    check_finished(bpy.ops.export_col.scene(filepath=str(coll),export_version="3",
        only_selected=True,use_active_collection=False,apply_transformations=True,
        export_face_groups=False,clean_mesh=True),coll)
    return {"room":room["name"],"model":name,"dff":rw_header(dff,0x10),
            "txd":rw_header(txd,0x16),"col":collision_header(coll,name),
            "status":"draft headers only; no native placement or collision acceptance"}

def main():
    if not bpy.app.background or bpy.data.filepath or "--" not in sys.argv:
        raise RuntimeError("Run fresh unsaved background Blender with arguments after --")
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--room",choices=ROOMS,action="append")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    for op in (bpy.ops.export_dff.scene,bpy.ops.scene.dragonff_txd_export,bpy.ops.export_col.scene):
        try: op.get_rna_type()
        except (RuntimeError,AttributeError) as e:
            raise RuntimeError("Enable compatible DragonFF DFF/TXD/COL exporters") from e
    colors,rooms=prepare(args.source.resolve(),args.room)
    out=args.output.resolve()
    out.mkdir(parents=True,exist_ok=False)
    try:
        atlas=out/"lwfratlas.png"
        atlas.write_bytes(png_atlas(colors))
        report=[export_room(room,colors,atlas,out) for room in rooms]
        (out/"export_report.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    except Exception:
        shutil.rmtree(out)
        raise
    print("Draft room export complete. No game files changed.")

if __name__=="__main__":
    main()
