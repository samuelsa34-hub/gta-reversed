"""Generate two original low-poly animal rig source projects in background Blender.

Run with --background --python-exit-code 1 --python this.py -- --output pet-rigs
The rigs and motion clips are Blender sources only, not compatible GTA ped DFF/IFP.
"""
import argparse
import math
from pathlib import Path
import sys
import bpy

def build(species, scale, output):
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj,do_unlink=True)
    for action in list(bpy.data.actions):
        bpy.data.actions.remove(action)
    def v(xyz): return tuple(n*scale for n in xyz)
    arm_data=bpy.data.armatures.new(species+"_skeleton")
    rig=bpy.data.objects.new(species+"_rig",arm_data)
    bpy.context.collection.objects.link(rig)
    rig.select_set(True)
    bpy.context.view_layer.objects.active=rig
    bpy.ops.object.mode_set(mode="EDIT")
    def bone(name,head,tail,parent=None):
        b=arm_data.edit_bones.new(name); b.head=v(head); b.tail=v(tail)
        if parent: b.parent=arm_data.edit_bones[parent]
    bone("root",(0,0,0),(0,0,.2))
    bone("spine",(0,.25,.48),(0,-.24,.48),"root")
    bone("neck",(0,-.24,.48),(0,-.36,.62),"spine")
    bone("head",(0,-.36,.62),(0,-.55,.62),"neck")
    bone("tail",(0,.31,.48),(0,.62,.56),"spine")
    for x,label in ((-.12,"L"),(.12,"R")):
        for y,side in ((-.22,"front"),(.22,"hind")):
            name=f"{side}_{label}"
            bone(name,(x,y,.42),(x,y,.19),"spine")
            bone(name+"_paw",(x,y,.19),(x,y,.03),name)
    bpy.ops.object.mode_set(mode="OBJECT")
    color=(.32,.19,.09,1) if species=="dog" else (.24,.26,.29,1)
    mat=bpy.data.materials.new(species+"_coat"); mat.diffuse_color=color
    nose=bpy.data.materials.new(species+"_nose"); nose.diffuse_color=(.04,.04,.04,1)
    pieces=[]
    def segment(name,loc,dimensions,bone_name,material=mat):
        bpy.ops.mesh.primitive_cube_add(size=1,location=v(loc))
        o=bpy.context.object; o.name=name; o.dimensions=v(dimensions)
        bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
        o.data.materials.append(material)
        vg=o.vertex_groups.new(name=bone_name)
        vg.add([p.index for p in o.data.vertices],1.0,"REPLACE")
        pieces.append(o)
    segment("body",(0,0,.47),(.32,.68,.32),"spine")
    segment("neck",(0,-.27,.55),(.24,.18,.26),"neck")
    segment("head",(0,-.42,.62),(.27,.29,.23),"head")
    segment("muzzle",(0,-.59,.57),(.18,.15,.12),"head",nose)
    for x,label in ((-.12,"L"),(.12,"R")):
        segment("ear_"+label,(x,-.39,.76),(.085,.10,.19),"head")
        for y,side in ((-.22,"front"),(.22,"hind")):
            name=f"{side}_{label}"
            segment(name,(x,y,.30),(.10,.10,.24),name)
            segment(name+"_paw",(x,y,.10),(.10,.13,.18),name+"_paw")
    segment("tail",(0,.47,.52),(.07,.31,.07),"tail")
    bpy.ops.object.select_all(action="DESELECT")
    for o in pieces: o.select_set(True)
    bpy.context.view_layer.objects.active=pieces[0]
    bpy.ops.object.join()
    mesh=bpy.context.object; mesh.name=species+"_mesh"
    modifier=mesh.modifiers.new("Animal skeleton","ARMATURE"); modifier.object=rig
    mesh.parent=rig
    bpy.context.view_layer.objects.active=rig
    rig.animation_data_create()
    names=[b.name for b in rig.pose.bones]
    for b in rig.pose.bones: b.rotation_mode="XYZ"
    def clip(name,frames):
        action=bpy.data.actions.new(species+"_"+name)
        action.use_fake_user=True
        rig.animation_data.action=action
        for frame,rotations in frames:
            for n in names:
                b=rig.pose.bones[n]
                b.rotation_euler=rotations.get(n,(0,0,0))
                b.keyframe_insert(data_path="rotation_euler",frame=frame,group=n)
        return action
    walk=[]
    for frame,phase in ((1,0),(7,math.pi/2),(13,math.pi),(19,3*math.pi/2),(25,2*math.pi)):
        swing=.36*math.sin(phase)
        walk.append((frame,{"front_L":(swing,0,0),"hind_R":(swing,0,0),
                            "front_R":(-swing,0,0),"hind_L":(-swing,0,0),
                            "tail":(0,0,.18*math.sin(phase))}))
    clip("walk_in_place",walk)
    clip("idle",[(1,{}),(18,{"head":(.06,0,.05)}),(36,{})])
    clip("eat",[(1,{}),(12,{"neck":(-.35,0,0),"head":(-.25,0,0)}),
                (24,{"neck":(-.32,0,0),"head":(-.20,0,0)}),(36,{})])
    clip("play",[(1,{}),(9,{"tail":(0,0,.40),"head":(0,0,.12)}),
                 (17,{"tail":(0,0,-.40),"head":(0,0,-.12)}),(25,{})])
    clip("rest_pose",[(1,{}),(24,{"front_L":(-.9,0,0),"front_R":(-.9,0,0),
                                  "hind_L":(.8,0,0),"hind_R":(.8,0,0),"neck":(-.2,0,0)}),
                      (48,{"front_L":(-.9,0,0),"front_R":(-.9,0,0),
                           "hind_L":(.8,0,0),"hind_R":(.8,0,0),"neck":(-.2,0,0)})])
    rig.animation_data.action=bpy.data.actions[species+"_idle"]
    bpy.context.scene.render.fps=24
    bpy.context.scene.frame_start=1; bpy.context.scene.frame_end=36
    bpy.context.scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=str(output/(species+".blend")))

def main():
    if not bpy.app.background or bpy.data.filepath:
        raise RuntimeError("Run from a fresh unsaved background Blender process")
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",type=Path,required=True)
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    output=args.output.resolve(); output.mkdir(parents=True,exist_ok=False)
    build("dog",1.0,output)
    # save_as_mainfile sets the filepath; build is confined to this process.
    build("cat",.55,output)

if __name__=="__main__":
    main()
