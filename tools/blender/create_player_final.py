"""Refine the exosuit against the approved Player sheet, retaining its rig.

Open player_exosuit.blend and pass --render to write the four review angles.
The editable model and the older exosuit are separate files.
"""

from pathlib import Path
import math
import sys

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2]
MODELS = ROOT / "assets/visual/models"
SOURCE = MODELS / "player_exosuit/player_exosuit.blend"
OUTPUT = MODELS / "player_final/player_final.blend"
REVIEW = ROOT / "visual/validation/player_final_v1"
if Path(bpy.data.filepath).resolve() != SOURCE:
    raise RuntimeError(f"Open {SOURCE} before running")
if OUTPUT.exists():
    raise RuntimeError(f"Move {OUTPUT} aside before rebuilding the editable model")

rig = bpy.data.objects["Player_Rig"]
armor = bpy.data.collections["Player_Exosuit_Armor"]
metal = bpy.data.materials["M05_Blackened_Metal"]
trim = bpy.data.materials["M02_Stitched_Trim"]
dark = bpy.data.materials["M03_Reinforcement"]
rubber = bpy.data.materials["M06_Rubber"]
paint = bpy.data.materials["M07_Worn_Orange"]


def remove(*names):
    for name in names:
        bpy.data.objects.remove(bpy.data.objects[name], do_unlink=True)


def modify(name, scale=None, delta=None, material=None):
    obj = bpy.data.objects[name]
    if scale:
        obj.scale = scale
    if delta:
        obj.location += Vector(delta)
    if material:
        obj.data.materials[0] = material
    return obj


def attach(obj, name, bone, material, world_only=False):
    obj.name = name
    for collection in list(obj.users_collection):
        collection.objects.unlink(obj)
    armor.objects.link(obj)
    obj.data.materials.append(material)
    obj.parent = rig
    obj.vertex_groups.new(name=bone).add(list(range(len(obj.data.vertices))), 1.0, "REPLACE")
    obj.modifiers.new("Armor_Follows_Rig", "ARMATURE").object = rig
    if world_only:
        obj["world_only"] = True
    return obj


def panel(name, center, size, bone, material, bevel=.005, world_only=False, angle=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj = bpy.context.object
    obj.dimensions = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    modifier = obj.modifiers.new("Machined_Edges", "BEVEL")
    modifier.width = bevel
    modifier.segments = 2
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    obj.rotation_euler.y = math.radians(angle)
    return attach(obj, name, bone, material, world_only)


def fastener(name, center, bone, radius=.007, world_only=False):
    bpy.ops.mesh.primitive_cylinder_add(vertices=10, radius=radius, depth=.006,
                                        location=center, rotation=(math.pi/2, 0, 0))
    return attach(bpy.context.object, name, bone, metal, world_only)


def rounded(name, center, radii, bone, material):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, location=center)
    obj = bpy.context.object
    obj.scale = radii
    for face in obj.data.polygons:
        face.use_smooth = True
    return attach(obj, name, bone, material)


def shield(name, center, width, height, depth, bone, material, taper=1.0,
           world_only=False, angle=0.0):
    """A plate with cut corners, a bevel and a smaller front face."""
    outline = ((-.34, -.50), (.34, -.50), (.50, -.33), (.50, .32),
               (.32, .50), (-.32, .50), (-.50, .32), (-.50, -.33))
    sections = ((.50, .90), (-.10, 1.0), (-.50, .87))
    verts = []
    radians = math.radians(angle)
    for plane, bevel in sections:
        for x, z in outline:
            x = x*width*bevel*(taper+(1-taper)*(z+.5))
            z = z*height*bevel
            verts.append((x*math.cos(radians)+z*math.sin(radians),
                          plane*depth, z*math.cos(radians)-x*math.sin(radians)))
    n = len(outline)
    faces = [tuple(reversed(range(n))), tuple(range(2*n, 3*n))]
    for ring in (0, 1):
        for i in range(n):
            a = ring*n+i
            b = ring*n+(i+1)%n
            faces.append((a, b, b+n, a+n))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    uv = mesh.uv_layers.new(name="Paint")
    for loop in mesh.loops:
        vertex = mesh.vertices[loop.vertex_index].co
        uv.data[loop.index].uv = (.11+.39*(vertex.x/width+.5),
                                  .09+.42*(vertex.z/height+.5))
    obj = bpy.data.objects.new(name, mesh)
    armor.objects.link(obj)
    obj.location = center
    return attach(obj, name, bone, material, world_only)


# Replace the rear canisters with the narrow open rail from the approved sheet.
for obj in list(armor.objects):
    if obj.name.startswith(("Back_Module_", "Back_Harness_", "Grenade_Right_Front_")):
        bpy.data.objects.remove(obj, do_unlink=True)
panel("Dorsal_Rail_Mount", (0, .171, 1.428), (.123, .040, .345),
      "chest", dark, world_only=True)
for side, sign in (("L", 1), ("R", -1)):
    panel(f"Dorsal_Rail.{side}", (sign*.039, .208, 1.450),
          (.029, .037, .417), "chest", metal, world_only=True)
    panel(f"Dorsal_Padded_Strap.{side}", (sign*.140, .142, 1.342),
          (.055, .027, .353), "chest", trim, world_only=True, angle=sign*26)
for index, z in enumerate((1.257, 1.389, 1.534, 1.641)):
    panel(f"Dorsal_Rail_Bridge.{index}", (0, .211, z), (.082, .035, .041),
          "chest", metal, world_only=True)
    fastener(f"Dorsal_Rail_Fastener.{index}", (0, .233, z), "chest", world_only=True)

# Set the silhouette with compact hard plates and leave the joint fabric open.
remove("Holster_Pistol_Right", "Sheath_Knife_Left", "Primary_Back_Mount",
       "Chest_Outer_Bib.L", "Chest_Outer_Bib.R")
modify("Helmet_Visor_Seal", (.98, 1, .83))
modify("Helmet_Nasal_Bridge", (.78, 1, .86))
remove("Helmet_Faceplate", "Helmet_Chin_Guard", "Chest_Backbone_Plate",
       "Chest_Center_Buckle", "Chest_Diagonal_Dark_Cut")
shield("Helmet_Faceplate", (0, -.144, 1.769), .170, .117, .056,
       "neck", dark, taper=.72)
shield("Helmet_Chin_Guard", (0, -.134, 1.718), .157, .039, .061,
       "neck", metal, taper=.72)
shield("Helmet_Forehead_Armor", (0, -.111, 1.904), .180, .086, .051,
       "neck", dark)
panel("Helmet_Orange_Forehead", (0, -.143, 1.912), (.053, .010, .063),
      "neck", paint, .004)
shield("Chest_Backbone_Plate", (0, -.177, 1.464), .259, .216, .064,
       "chest", metal, taper=.78)
# The main plate is graphite, with an orange stripe shaped as a separate layer.
modify("Chest_Diagonal_Orange", material=dark)
panel("Chest_Orange_Diagonal_Accent", (.049, -.217, 1.459),
      (.138, .009, .042), "chest", paint, .003, angle=-40)
for side, sign in (("L", 1), ("R", -1)):
    cheek = bpy.data.objects[f"Helmet_Cheek.{side}"]
    cheek.scale = (1, .72, .87)
    cheek.rotation_euler.y = sign*math.radians(13)
    for z in (1.843, 1.903):
        fastener(f"Helmet_Forehead_Fastener.{side}.{z}",
                 (sign*.046, -.132 if z < 1.9 else -.113, z), "neck")
    remove(f"Shoulder_Front_Orange.{side}", f"Upper_Arm_Orange_Band.{side}",
           f"Boot_Orange_Toe_Clip.{side}", f"Shin_Orange_Front.{side}",
           f"Shoulder_Orange_Shell.{side}", f"Forearm_Orange_Cuff.{side}",
           f"Forearm_Dark_Inner.{side}", f"Knee_Orange_Pad.{side}", f"Glove_Backplate.{side}")
    modify(f"Shoulder_Pad_Base.{side}", (.90, .89, .79))
    shoulder = shield(f"Shoulder_Orange_Shell.{side}", (sign*.335, -.072, 1.491),
                      .173, .112, .032, f"clavicle.{side}", paint, world_only=True,
                      angle=sign*27)
    shoulder.rotation_euler.x = math.radians(48)
    shield(f"Forearm_Metal_Guard.{side}", (sign*.487, -.134, 1.043),
           .143, .202, .046, f"forearm.{side}", metal, taper=.75, angle=-sign*10)
    shield(f"Forearm_Orange_Cuff.{side}", (sign*.488, -.163, 1.044),
           .108, .157, .018, f"forearm.{side}", paint, taper=.75, angle=-sign*10)
    shield(f"Forearm_Inner_Guard.{side}", (sign*.479, -.013, 1.044),
           .118, .172, .033, f"forearm.{side}", dark, taper=.77, angle=-sign*10)
    panel(f"Forearm_Orange_Edge.{side}", (sign*.479, .008, 1.036),
          (.052, .014, .122), f"forearm.{side}", paint, .004, angle=-sign*10)
    shield(f"Knee_Graphite_Base.{side}", (sign*.170, -.151, .556),
           .177, .155, .048, f"shin.{side}", dark, taper=.73)
    shield(f"Knee_Orange_Pad.{side}", (sign*.170, -.179, .555),
           .134, .115, .018, f"shin.{side}", paint, taper=.73)
    shield(f"Glove_Backplate.{side}", (sign*.518, -.177, .837),
           .093, .071, .014, f"hand.{side}", dark, taper=.88)
    modify(f"Boot_Instep_Armor.{side}", (.93, .94, .76))
    modify(f"Shin_Armor_Spine.{side}", (.91, 1, .94), material=dark)
    panel(f"Shin_Orange_Rim.{side}", (sign*.231, -.158, .332), (.026, .023, .249),
          f"shin.{side}", paint, .004, angle=sign*5)
    for z in (.245, .405):
        fastener(f"Shin_Bolt.{side}.{z}", (sign*.122, -.160, z), f"shin.{side}", .008)
    for finger in range(4):
        rounded(f"Glove_Knuckle.{side}.{finger}",
                (sign*(.479+finger*.026), -.177, .796),
                (.008, .009, .014), f"hand.{side}", dark)

# The left-front clip stays in the game mesh. The round prop is a placement
# guide in Blender, where it is safe to show a carried item independently.
panel("Belt_Grenade_Left_Clip", (.124, -.234, 1.02), (.037, .038, .065),
      "pelvis", metal, .004)
guide = rounded("Review_Grenade_Left", (.124, -.254, .962), (.037, .038, .044),
                "pelvis", dark)
guide["review_only"] = True
band = panel("Review_Grenade_Orange_Mark", (.124, -.292, .962),
             (.021, .009, .046), "pelvis", paint, .003)
band["review_only"] = True
for name, bone, point in (
    ("SOCKET_PRIMARY_BACK", "chest", (0, .235, 1.545)),
    ("SOCKET_PISTOL_RIGHT_HIP", "thigh.R", (-.302, -.024, .883)),
    ("SOCKET_KNIFE_LEFT_HIP", "thigh.L", (.296, -.025, .888)),
    ("SOCKET_GRENADE_LEFT_FRONT", "pelvis", (.124, -.254, .962)),
):
    socket = bpy.data.objects[name]
    matrix = socket.matrix_world.copy()
    matrix.translation = Vector(point)
    socket.parent_bone = bone
    bpy.context.view_layer.update()
    socket.matrix_world = matrix

rig["source_reference_exosuit"] = "visual/proposals/player_final_v1/player_final_v1.png"
rig["exosuit_status"] = "Approved concept; playable preview"
scene = bpy.context.scene
rig.animation_data.action = bpy.data.actions["Idle"]
scene.frame_set(1)
bpy.context.view_layer.update()
bpy.context.preferences.filepaths.save_version = 0
OUTPUT.parent.mkdir(parents=True, exist_ok=True)
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(OUTPUT), compress=True)

arguments = sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
if "--render" in arguments:
    REVIEW.mkdir(parents=True, exist_ok=True)
    camera = scene.camera
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 2.25
    scene.render.resolution_x = 660
    scene.render.resolution_y = 860
    scene.render.resolution_percentage = 100
    scene.cycles.samples = 16
    for name, location in (("frente", (0, -5, 1.0)), ("direita", (-5, 0, 1.0)),
                           ("costas", (0, 5, 1.0)), ("esquerda", (5, 0, 1.0))):
        camera.location = location
        camera.rotation_euler = (Vector((0, 0, 1.0)) - camera.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = str(REVIEW / f"{name}.png")
        bpy.ops.render.render(write_still=True)
