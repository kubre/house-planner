import hashlib
import json
import math
import struct
import subprocess
import sys
import urllib.parse
import uuid
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROLES = ["PrimaryFabric", "AccentFabric", "Sheet", "Wood", "DarkWood", "Metal", "DarkMetal", "Shell", "Ceramic", "LampShade", "Leaf", "ShadedLeaf", "SunlitLeaf", "Stem", "Soil"]
CLOTH, FURNITURE = math.pi, math.radians(42)
BLENDERKIT = {
    "sofa": "a352cda3-7775-45b8-9bfb-1ed573f2e718",
    "armchair": "bf356937-e6e7-4a2e-91c7-c1251d1a406b",
    "bed": "3a845132-df64-4f02-8da6-44229fe774e4",
    "office_chair": "eaeba31c-8d32-4d47-b3ce-2a494ce2b17f",
    "lamp": "268de6fe-b7a4-44b0-82f7-c5545ce610b5",
}


def fetch(url, path):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["curl", "-sfL", "-A", "asset-pack-script", url, "-o", path], check=True)
    return path


def poly_haven(folder, name):
    files = json.loads(fetch(f"https://api.polyhaven.com/files/{name}", folder / f"{name}.json").read_text())["gltf"]["1k"]["gltf"]
    for part, file in files["include"].items():
        fetch(file["url"], folder / name / part)
    return fetch(files["url"], folder / name / f"{name}.gltf")


def blenderkit(folder, name):
    path = folder / f"{name}.glb"
    if not path.exists():
        query = urllib.parse.quote(f"asset_base_id:{BLENDERKIT[name]}")
        found = json.loads(fetch(f"https://www.blenderkit.com/api/v1/search/?query={query}", folder / f"{name}.json").read_text())["results"][0]
        assert found["license"] == "cc_zero", found["license"]
        link = next(file["downloadUrl"] for file in found["files"] if file["fileType"] == "gltf")
        fetch(json.loads(fetch(f"{link}?scene_uuid={uuid.uuid4()}", folder / f"{name}-link.json").read_text())["filePath"], path)
    return path


class Mesh:
    def __init__(self, points, faces):
        self.points, self.faces = np.asarray(points, np.float64).reshape(-1, 3), np.asarray(faces, np.int64).reshape(-1, 3)

    def moved(self, change):
        return Mesh(change(self.points), self.faces)

    def picked(self, chosen):
        used, faces = np.unique(self.faces[chosen], return_inverse=True)
        return Mesh(self.points[used], faces.reshape(-1, 3))


def joined(meshes):
    starts = np.cumsum([0] + [len(m.points) for m in meshes])
    return Mesh(np.concatenate([m.points for m in meshes]), np.concatenate([m.faces + start for m, start in zip(meshes, starts)]))


def arrays(object):
    data = object.data
    data.calc_loop_triangles()
    points, faces = np.zeros(len(data.vertices) * 3), np.zeros(len(data.loop_triangles) * 3, np.int64)
    data.vertices.foreach_get("co", points)
    data.loop_triangles.foreach_get("vertices", faces)
    turn = np.array(object.matrix_world)
    points = points.reshape(-1, 3) @ turn[:3, :3].T + turn[:3, 3]
    _, first, same = np.unique(np.round(points, 5), axis=0, return_index=True, return_inverse=True)
    faces = same.reshape(-1)[faces].reshape(-1, 3)
    return Mesh(points[first], faces[(faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 2] != faces[:, 0])])


def opened(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(path))
    bpy.context.view_layer.update()
    return {o.name: arrays(o) for o in bpy.context.scene.objects if o.type == "MESH"}


def islands(mesh):
    label = np.arange(len(mesh.points))
    while True:
        least = label[mesh.faces].min(1)
        before = label.copy()
        for k in range(3):
            np.minimum.at(label, mesh.faces[:, k], least)
        label = label[label]
        if (label == before).all():
            break
    names = label[mesh.faces[:, 0]]
    return [mesh.picked(names == name) for name in np.unique(names)]


def within(mesh, low, high):
    middle = [(m, (m.points.min(0) + m.points.max(0)) / 2) for m in islands(mesh)]
    return joined([m for m, c in middle if (c > low).all() and (c < high).all()])


def object_of(mesh):
    data = bpy.data.meshes.new("mesh")
    data.from_pydata(mesh.points.tolist(), [], mesh.faces.tolist())
    made = bpy.data.objects.new("mesh", data)
    bpy.context.scene.collection.objects.link(made)
    return made


def reduced(mesh, count):
    if len(mesh.faces) <= count:
        return mesh
    source = object_of(mesh)
    change = source.modifiers.new("reduce", "DECIMATE")
    change.ratio = count / len(mesh.faces)
    result = bpy.data.objects.new("reduced", bpy.data.meshes.new_from_object(source.evaluated_get(bpy.context.evaluated_depsgraph_get())))
    return arrays(result)


def subdivided(mesh):
    source = object_of(mesh)
    source.modifiers.new("subdivide", "SUBSURF").levels = 1
    return arrays(bpy.data.objects.new("subdivided", bpy.data.meshes.new_from_object(source.evaluated_get(bpy.context.evaluated_depsgraph_get()))))


def rounded(mesh, spacing, repeats):
    source = object_of(mesh)
    source.modifiers.new("rebuild", "REMESH").voxel_size = spacing
    ease = source.modifiers.new("ease", "SMOOTH")
    ease.factor, ease.iterations = 0.5, repeats
    return arrays(bpy.data.objects.new("rounded", bpy.data.meshes.new_from_object(source.evaluated_get(bpy.context.evaluated_depsgraph_get()))))


def face_normals(mesh):
    a, b, c = (mesh.points[mesh.faces[:, k]] for k in range(3))
    return np.cross(b - a, c - a)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-20)


def corner_normals(mesh, crease):
    area = face_normals(mesh)
    flat = unit(area)
    out = np.zeros((len(mesh.faces), 3, 3))
    around = [[] for _ in mesh.points]
    for i, face in enumerate(mesh.faces):
        for k in range(3):
            around[face[k]].append(i)
    limit = math.cos(crease) - 1e-6
    for i, face in enumerate(mesh.faces):
        for k in range(3):
            near = np.array(around[face[k]])
            out[i, k] = area[near[flat[near] @ flat[i] >= limit]].sum(0)
    return unit(out)


def shaded(mesh, source, crease):
    normals = corner_normals(mesh, crease)
    if crease != CLOTH or len(source.faces) == len(mesh.faces):
        return normals
    detail = corner_normals(source, crease)
    tree = BVHTree.FromPolygons(source.points.tolist(), source.faces.tolist())
    smooth = np.zeros((len(mesh.points), 3))
    smooth[mesh.faces] = normals
    for i, point in enumerate(mesh.points):
        place, _, near, _ = tree.find_nearest(Vector(point))
        a, b, c = source.points[source.faces[near]]
        share = np.linalg.lstsq(np.stack((b - a, c - a), 1), np.array(place) - a, rcond=None)[0].clip(0, 1)
        way = unit(detail[near].T @ np.array([max(1 - share.sum(), 0), *share]))
        if way @ smooth[i] > 0.6:
            smooth[i] = way
    return smooth[mesh.faces]


def aligned(mesh):
    middle = mesh.points.mean(0)
    axes = np.linalg.eigh(np.cov((mesh.points - middle).T))[1].T[::-1]
    points = (mesh.points - middle) @ axes.T
    turns = [np.array([[math.cos(t), -math.sin(t), 0], [math.sin(t), math.cos(t), 0], [0, 0, 1]]) for t in np.linspace(0, math.pi, 180, False)]
    turn = min((t for t in turns if np.ptp(points @ t[0]) >= np.ptp(points @ t[1])), key=lambda t: np.ptp(points @ t[0]) * np.ptp(points @ t[1]))
    return Mesh(points @ turn.T, mesh.faces)


def sheet(low, high, across, along, thick, ripple):
    made = bmesh.new()
    top, bottom = {}, {}
    for i in range(across + 1):
        for j in range(along + 1):
            x, y = low[0] + (high[0] - low[0]) * i / across, low[1] + (high[1] - low[1]) * j / along
            rise = high[2] + ripple * (math.sin(7.1 * x + 3.3 * y) + math.sin(8.7 * y - 4.1 * x) + math.sin(15.3 * x + 1.7 * y)) / 3
            top[i, j] = made.verts.new((x, y, rise))
            edge = i in (0, across) or j in (0, along)
            bottom[i, j] = top[i, j] if edge else made.verts.new((x, y, rise - thick))
    for i in range(across):
        for j in range(along):
            corners = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
            made.faces.new([top[c] for c in corners])
            under = [bottom[c] for c in reversed(corners)]
            if any(bottom[c] != top[c] for c in corners):
                made.faces.new(under)
    data = bpy.data.meshes.new("sheet")
    made.to_mesh(data)
    made.free()
    cloth = bpy.data.objects.new("sheet", data)
    bpy.context.scene.collection.objects.link(cloth)
    return cloth


def draped(cloth, colliders, frames, mass, stiffness, bending, pressure, growth):
    for mesh in colliders:
        solid = object_of(mesh)
        solid.modifiers.new("solid", "COLLISION")
        solid.collision.thickness_outer, solid.collision.cloth_friction = 0.004, 80
    change = cloth.modifiers.new("cloth", "CLOTH")
    s, c = change.settings, change.collision_settings
    s.quality, s.mass, s.bending_stiffness, s.shear_stiffness, s.shrink_min = 6, mass, bending, 5, -growth
    s.tension_stiffness = s.compression_stiffness = stiffness
    s.use_pressure, s.uniform_pressure_force = pressure > 0, pressure
    c.collision_quality, c.distance_min, c.use_self_collision, c.self_distance_min = 3, 0.005, True, 0.004
    change.point_cache.frame_end = frames
    for frame in range(1, frames + 1):
        bpy.context.scene.frame_set(frame)
    return arrays(bpy.data.objects.new("draped", bpy.data.meshes.new_from_object(cloth.evaluated_get(bpy.context.evaluated_depsgraph_get()))))


def lifted(mesh, below, gap):
    tree = BVHTree.FromPolygons(below.points.tolist(), below.faces.tolist())
    points = mesh.points.copy()
    for i, p in enumerate(points):
        place, normal, _, _ = tree.find_nearest(Vector(p))
        rise = (Vector(p) - place).dot(normal)
        if rise < gap:
            points[i] = np.array(place + normal * gap)
    return Mesh(points, mesh.faces)


def sofa(folder):
    body = opened(blenderkit(folder, "sofa"))["sofa.001"]
    seat, back = within(body, (-0.2, -0.3, 0), (0.2, 0, 0.35)), within(body, (-0.2, 0.2, 0.3), (0.2, 0.5, 0.5))
    arm = within(body, (1.3, -0.3, 0), (1.7, 0.3, 0.5))
    return {name: [("PrimaryFabric", mesh, count, CLOTH)] for name, mesh, count in (("SofaSeat", rounded(seat, 0.012, 12), 1300), ("SofaBack", rounded(back, 0.012, 30), 1500), ("SofaArm", rounded(arm, 0.012, 12), 1200))}


def armchair(folder):
    parts = islands(opened(blenderkit(folder, "armchair"))["Vintage Armchair"])
    feet = [m for m in parts if m.points[:, 2].max() < 0.1]
    soft = [m for m in parts if m.points[:, 2].max() >= 0.1]
    return {"Armchair": [("PrimaryFabric", m, len(m.faces) * 4200 // 24000, CLOTH) for m in soft] + [("DarkWood", joined(feet), 200, FURNITURE)]}


def bed(folder):
    parts = islands(opened(blenderkit(folder, "bed"))["Master bed"])
    middle = [(m, (m.points.min(0) + m.points.max(0)) / 2, np.ptp(m.points, 0)) for m in parts]
    head = next(m for m, c, size in middle if size[2] > 0.8)
    mattress = next(m for m, c, size in middle if size[1] > 2 and c[2] > 0.38)
    rest = joined([m for m, c, size in middle if m is not head and m is not mattress and not (abs(c[0]) < 0.1 and size[0] < 0.2)])
    solid = [head, mattress, rest]
    duvet = draped(sheet((-0.95, -1.4, 0), (0.95, 0.3, 0.6), 66, 56, 0.025, 0.08), solid, 40, 0.35, 30, 0.05, 4, 0.1)
    for made in list(bpy.context.scene.objects):
        bpy.data.objects.remove(made)
    bpy.context.scene.frame_set(1)
    top = duvet.points[:, 2].max()
    throw = draped(sheet((-0.94, -1.0, 0), (0.94, -0.45, top + 0.03), 66, 20, 0.012, 0.03), [duvet], 40, 0.3, 15, 0.2, 0, 0.05)
    return {"Bed": [("Wood", rest, 460, FURNITURE), ("AccentFabric", lifted(throw, duvet, 0.012), 1000, CLOTH), ("PrimaryFabric", head, 500, CLOTH), ("Sheet", mattress, 188, FURNITURE), ("PrimaryFabric", duvet, 2800, CLOTH)]}


def pillows(folder):
    rest = aligned(max(islands(opened(poly_haven(folder, "vintage_day_bed"))["vintage_day_bed"]), key=lambda m: m.points[:, 0].min()))
    throw = aligned(opened(poly_haven(folder, "throw_pillows_01"))["throw_pillows_01_pillow02"])
    return {"BedPillow": [("Sheet", rest, 900, CLOTH)], "ThrowPillow": [("AccentFabric", throw.moved(lambda p: p[:, [0, 2, 1]]), 800, CLOTH)]}


def dining_chair(folder):
    parts = islands(opened(poly_haven(folder, "dining_chair_02"))["dining_chair_02"])
    legs = joined([m for m in parts if m.points[:, 2].min() < 0.02])
    soft = joined([m for m in parts if m.points[:, 2].min() >= 0.02])
    return {"DiningChair": [("PrimaryFabric", soft, 3000, CLOTH), ("DarkWood", legs, 220, FURNITURE)]}


def office_chair(folder):
    parts = opened(blenderkit(folder, "office_chair"))
    metal = joined([parts["bearing_plate"], parts["legs"]])
    arms = joined([parts["hand_support"], parts["hand_support_strip"]])
    return {"OfficeChair": [("Shell", subdivided(parts["base_chair"]), 1900, CLOTH), ("AccentFabric", subdivided(joined([parts["sit"], parts["head"]])), 1100, CLOTH), ("DarkMetal", arms, 700, FURNITURE), ("Metal", metal, 700, FURNITURE)]}


def soil(radius, height, ripple):
    rings, sides = 5, 20
    points = [(0, 0, height + ripple)]
    for i in range(1, rings + 1):
        for j in range(sides):
            turn = 2 * math.pi * (j + 0.5 * (i % 2)) / sides
            points.append((radius * i / rings * math.cos(turn), radius * i / rings * math.sin(turn), height + ripple * math.sin(2.7 * i + 5.1 * j + math.cos(3.3 * i * j))))
    faces = [(0, 1 + j, 1 + (j + 1) % sides) for j in range(sides)]
    for i in range(rings - 1):
        for j in range(sides):
            a, b = 1 + i * sides + j, 1 + i * sides + (j + 1) % sides
            faces += [(a, a + sides, b), (b, a + sides, b + sides)]
    return Mesh(points, faces)


def foliage(leaves, count):
    groups = {"Leaf": [], "ShadedLeaf": [], "SunlitLeaf": []}
    found = islands(leaves)
    rise = np.argsort(np.argsort([m.points[:, 2].mean() for m in found])) / len(found)
    for i, leaf in enumerate(found):
        level = rise[i] + 0.35 * math.sin(12.9898 * i)
        groups["ShadedLeaf" if level < 0.3 else "SunlitLeaf" if level > 0.85 else "Leaf"].append(leaf)
    return [(role, joined(group), count * sum(len(m.faces) for m in group) // len(leaves.faces), CLOTH) for role, group in groups.items() if group]


def plants(folder):
    small = opened(poly_haven(folder, "potted_plant_04"))
    out = {"Succulent": [("Ceramic", small["potted_plant_04_pot"], 420, FURNITURE), ("Soil", soil(0.071, 0.142, 0.003), 180, CLOTH)] + foliage(small["potted_plant_04_plant"], 2200)}
    middle = opened(poly_haven(folder, "potted_plant_02"))
    pot = ("Ceramic", middle["potted_plant_02_pot"], 560, FURNITURE)
    earth = ("Soil", soil(0.205, 0.318, 0.008), 180, CLOTH)
    out["LeafyPlant"] = [pot, earth] + foliage(middle["potted_plant_02_leaves"], 3000)
    tall = opened(poly_haven(folder, "pachira_aquatica_01"))
    planted = lambda p: (p - (4.03, 0.07, 0)) * 0.8 + (0, 0, 0.31)
    out["TallPlant"] = [pot, earth, ("Stem", tall["pachira_aquatica_01_bark_d"].moved(planted), 460, CLOTH)] + foliage(tall["pachira_aquatica_01_leaves_d"].moved(planted), 3800)
    return out


def lamp(folder):
    vase = opened(poly_haven(folder, "ceramic_vase_01"))
    shade = opened(blenderkit(folder, "lamp"))["Lamp_Cover"]
    return {"Vase": [("Ceramic", joined(list(vase.values())), 1100, FURNITURE)], "LampShade": [("LampShade", shade, 700, FURNITURE)]}


ORDER = ["SofaSeat", "SofaBack", "SofaArm", "Armchair", "Bed", "BedPillow", "ThrowPillow", "DiningChair", "OfficeChair", "Succulent", "LeafyPlant", "TallPlant", "Vase", "LampShade"]


def packed(parts):
    made = []
    for role, source, count, crease in parts:
        mesh = reduced(source, count)
        made.append((role, mesh, shaded(mesh, source, crease)))
    points = np.concatenate([m.points for _, m, _ in made])
    low, size = points.min(0), np.ptp(points, 0)
    corners, faces, spans = [], [], []
    for role, mesh, normals in made:
        places = np.round((mesh.points[mesh.faces] - low) / size * [1, -1, 1] * 65535 + [0, 65535, 0]).astype(np.int64)
        ways = normals * [1, -1, 1] * size
        ways = ways / np.abs(ways).sum(-1, keepdims=True)
        flat = ways[..., :2]
        folded = np.where(ways[..., 2:] >= 0, flat, (1 - np.abs(flat[..., ::-1])) * np.where(flat < 0, -1, 1))
        row = np.concatenate([places, np.round(folded * 32767).astype(np.int64) & 65535], -1).reshape(-1, 5)
        faces.append(np.arange(len(row)).reshape(-1, 3) + sum(len(c) for c in corners))
        corners.append(row)
        spans.append((ROLES.index(role), len(mesh.faces)))
    corners, same = np.unique(np.concatenate(corners), axis=0, return_inverse=True)
    faces = same.reshape(-1)[np.concatenate(faces)]
    assert len(corners) < 65536
    return size, spans, corners.astype("<u2"), faces.astype("<u2")


def main(folder, target):
    models = {}
    for part in (sofa, armchair, bed, pillows, dining_chair, office_chair, plants, lamp):
        models |= {name: packed(parts) for name, parts in part(folder).items()}
    header, body = struct.pack("<4sI", b"HPM1", len(ORDER)), b""
    for name in ORDER:
        size, spans, corners, faces = models[name]
        header += struct.pack("<3I", len(spans), len(corners), len(faces)) + b"".join(struct.pack("<2I", *span) for span in spans)
        body += corners.tobytes() + faces.tobytes()
        print(f"{name:12} {len(faces):6} triangles {len(corners):6} corners  {size.round(3)} m  {[(ROLES[r], n) for r, n in spans]}")
    target.write_bytes(header + body)
    print(target, len(header + body), hashlib.sha256(header + body).hexdigest())


if __name__ == "__main__":
    given = sys.argv[sys.argv.index("--") + 1:]
    main(Path(given[0]).resolve(), Path(given[1]).resolve())
