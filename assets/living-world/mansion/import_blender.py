# SPDX-License-Identifier: CC0-1.0
# Run with Blender in a new or disposable project. Does not delete existing objects.
# blender --background --python import_blender.py -- /absolute/path/estate.blend
import bpy
import json
import pathlib
import sys

root = pathlib.Path(__file__).resolve().parent / "generated"
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if len(args) != 1:
    raise SystemExit("Supply an output .blend path after --")
out = pathlib.Path(args[0]).resolve()
if out.suffix.lower() != ".blend" or out.exists():
    raise SystemExit("Output must be a new .blend file; refusing overwrite.")
if bpy.data.collections.get("LW_Estate_Stations"):
    raise SystemExit("Estate markers already exist in this scene.")
bpy.ops.import_scene.gltf(filepath=str(root / "estate.glb"))
manifest = json.loads((root / "estate.json").read_text(encoding="utf-8"))
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 1.0

def collection(name):
    c = bpy.data.collections.new(name)
    scene.collection.children.link(c)
    return c

stations = collection("LW_Estate_Stations")
parking = collection("LW_Estate_Parking")
for item in manifest["stations"]:
    obj = bpy.data.objects.new("LW_STATION_%02d_%s" % (item["id"], item["type"]), None)
    obj.empty_display_type = "SPHERE"
    obj.empty_display_size = 0.35
    obj.location = item["local"]
    obj["station_type"] = item["type"]
    obj["station_id"] = item["id"]
    stations.objects.link(obj)
for item in manifest["parking"]:
    obj = bpy.data.objects.new("LW_PARK_%02d" % item["id"], None)
    obj.empty_display_type = "ARROWS"
    obj.empty_display_size = 0.8
    obj.location = item["center"]
    obj["heading_degrees"] = item["heading"]
    parking.objects.link(obj)
bpy.ops.wm.save_as_mainfile(filepath=str(out))
