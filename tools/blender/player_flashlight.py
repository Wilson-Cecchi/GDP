"""Create the chest lamp with --create, or export an opened lamp .blend."""

import math
from pathlib import Path
import struct
import sys

import bpy


ASSETS = Path(__file__).resolve().parents[2] / "assets/visual/models/player_flashlight"
SOURCE = ASSETS / "player_flashlight.blend"
MATERIALS = ("Graphite housing", "Dark steel", "Optic")


def material(name, color, roughness, metalness):
    result = bpy.data.materials.new(name)
    result.diffuse_color = (*color, 1)
    result.use_nodes = True
    surface = result.node_tree.nodes["Principled BSDF"]
    surface.inputs["Base Color"].default_value = (*color, 1)
    surface.inputs["Roughness"].default_value = roughness
    surface.inputs["Metallic"].default_value = metalness
    return result


def part(name, group, surface, bevel=0.0):
    obj = bpy.context.object
    obj.name = name
    obj["lamp_part"] = group
    obj.data.materials.append(surface)
    if bevel:
        edge = obj.modifiers.new("Chamfer", "BEVEL")
        edge.width = bevel
        edge.segments = 2
    return obj


def box(name, position, dimensions, group, surface, bevel=0.001):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position)
    bpy.context.object.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return part(name, group, surface, bevel)


def ring(name, position, outer, inner, depth, surface):
    # Blender -Y is the beam direction. The center of the lens surface
    # is at (0, -0.098, 0) relative to the aiming pivot.
    sides = 16
    vertices = [
        (position[0] + radius * math.cos(i * math.tau / sides),
         position[1] + depth * end,
         position[2] + radius * math.sin(i * math.tau / sides))
        for radius, end in ((outer, -0.5), (outer, 0.5), (inner, 0.5), (inner, -0.5))
        for i in range(sides)
    ]
    faces = [(row * sides + i, row * sides + (i + 1) % sides,
              ((row + 1) % 4) * sides + (i + 1) % sides,
              ((row + 1) % 4) * sides + i)
             for row in range(4) for i in range(sides)]
    # The outer wall must face away from the center.
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], [tuple(reversed(face)) for face in faces])
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    return part(name, 1, surface, 0.001)


def create():
    if SOURCE.exists():
        raise RuntimeError(f"Move {SOURCE} aside before recreating the lamp")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    graphite = material(MATERIALS[0], (0.045, 0.051, 0.057), .76, .08)
    steel = material(MATERIALS[1], (0.10, 0.12, 0.135), .46, .70)
    lens = material(MATERIALS[2], (0.39, 0.53, 0.63), .25, .12)
    box("Strap backplate", (0, .028, 0), (.082, .018, .111), 0, graphite, .006)
    for side in (-1, 1):
        box(f"Pivot jaw {side:+}", (side * .034, .007, 0),
            (.015, .042, .047), 0, graphite, .004)
    box("Sealed lamp body", (0, -.036, 0), (.056, .095, .055), 1, graphite, .009)
    for z in (-.025, .025):
        for y in (-.026, -.044, -.062):
            box("Housing rib", (0, y, z), (.064, .007, .010), 1, steel, .002)
    for side in (-1, 1):
        box(f"Lens guard {side:+}", (side * .032, -.082, 0),
            (.012, .030, .034), 1, graphite, .003)
    ring("Retaining bezel", (0, -.093, 0), .033, .026, .018, steel)
    bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=.026, depth=.003,
                                       location=(0, -.0965, 0),
                                       rotation=(math.pi / 2, 0, 0))
    part("Recessed optic", 1, lens)
    bpy.ops.object.select_all(action="SELECT")
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == "VIEW_3D":
                area.spaces.active.region_3d.view_distance = .34
                area.spaces.active.shading.color_type = "MATERIAL"
    ASSETS.mkdir(parents=True, exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE), compress=True)


def export():
    if Path(bpy.data.filepath).resolve() != SOURCE:
        raise RuntimeError(f"Open {SOURCE} before exporting the lamp")
    groups = {}
    depsgraph = bpy.context.evaluated_depsgraph_get()
    for obj in sorted(bpy.data.objects, key=lambda item: item.name):
        if obj.type != "MESH" or "lamp_part" not in obj:
            continue
        group = int(obj["lamp_part"])
        surface = MATERIALS.index(obj.data.materials[0].name)
        vertices = groups.setdefault((group, surface), [])
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        normal_matrix = obj.matrix_world.to_3x3().inverted().transposed()
        mesh.calc_loop_triangles()
        for tri in mesh.loop_triangles:
            # The axis swap (X, Z, Y) is a reflection, so reverse the winding.
            for loop_id in (tri.loops[0], tri.loops[2], tri.loops[1]):
                point = obj.matrix_world @ mesh.vertices[mesh.loops[loop_id].vertex_index].co
                normal = (normal_matrix @ mesh.corner_normals[loop_id].vector).normalized()
                vertices.append((point.x, point.z, point.y, normal.x, normal.z, normal.y,
                                 point.x * 10, point.y * 10))
        evaluated.to_mesh_clear()
    if set(groups) != {(0, 0), (1, 0), (1, 1), (1, 2)}:
        raise RuntimeError("Lamp must contain its bracket, housing, steel and optic")
    payload = bytearray(b"ISEMESH1") + struct.pack("<I", len(groups))
    for (group, surface), vertices in sorted(groups.items()):
        count = len(vertices)
        payload.extend(struct.pack("<II3fII", group, surface, 0, 0, 0, count, count))
        for vertex in vertices:
            payload.extend(struct.pack("<8f", *vertex))
        payload.extend(struct.pack(f"<{count}I", *range(count)))
    SOURCE.with_suffix(".isemesh").write_bytes(payload)
    print(f"Flashlight triangles: {sum(map(len, groups.values())) // 3}")


if "--create" in sys.argv:
    create()
export()
