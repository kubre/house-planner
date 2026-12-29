import hashlib
import json
import math
import struct
import subprocess
import sys
import urllib.parse
import uuid
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROLES = ["PrimaryFabric", "AccentFabric", "Sheet", "Wood", "DarkWood", "Metal", "DarkMetal", "Shell", "Ceramic", "LampShade", "Leaf", "ShadedLeaf", "SunlitLeaf", "Stem", "Soil"]
CLOTH, FURNITURE = math.pi, math.radians(42)
BED_CORE, BED_ROUND, BED_SHOULDER, BED_TOP, BED_FALLS = (0.737, -1.164), 0.07, 0.115, 0.511, (0.05, 0.105, 0.16, 0.215)
RUNNER, CUFF, DUVET, GAP = (-0.98, -0.52), (-0.03, 0.27), 0.028, 0.004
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


def smooth(value):
    t = np.clip(value, 0, 1)
    return t * t * (3 - 2 * t)


def bedding_place(flat, rise):
    x, y = flat.T
    core = np.stack((np.clip(x, -BED_CORE[0], BED_CORE[0]), np.maximum(y, BED_CORE[1])), 1)
    away = np.linalg.norm(flat - core, axis=1)
    out = (flat - core) / np.maximum(away, 1e-9)[:, None]
    turn = np.minimum(away / BED_ROUND, math.pi / 2)
    fall = np.maximum(away - BED_ROUND * math.pi / 2, 0)
    part = smooth((away - BED_ROUND) / (BED_ROUND * math.pi / 2 + BED_FALLS[-1] - BED_ROUND))
    crown = (1 - (np.clip(x / BED_CORE[0], -1, 1)) ** 4) ** 2 * smooth((y - BED_CORE[1]) / 0.4)
    ease = 0.5 + (np.sin(6.1 * x + 3.7 * y + 0.8 * np.sin(4.3 * y)) + np.sin(9.2 * y - 3.4 * x + 1.1)) / 4
    fold = 0.5 + 0.5 * np.sin(10 * (core[:, 1] + 0.7 * core[:, 0]) + 1.7 * np.sin(5 * core[:, 1] - 3 * core[:, 0]) + np.sign(x))
    corner = (2 * out[:, 0] * out[:, 1]) ** 2
    loft = crown * (0.03 + 0.024 * ease) + part * (0.011 * fold * (1 - corner) + 0.012 * corner)
    side, level = BED_ROUND * np.sin(turn) + 0.03 * fall, BED_TOP - BED_SHOULDER * (1 - np.cos(turn)) - fall
    normal = np.concatenate((out * np.sin(turn)[:, None], np.cos(turn)[:, None]), 1)
    return np.concatenate((core + out * side[:, None], level[:, None]), 1) + normal * (loft + rise)[:, None]


def grid(across, along):
    points = np.array([(x, y) for y in along for x in across])
    wide = len(across)
    cells = [(j * wide + i, j * wide + i + 1, (j + 1) * wide + i + 1, (j + 1) * wide + i) for j in range(len(along) - 1) for i in range(wide - 1)]
    return points, np.array([face for a, b, c, d in cells for face in ((a, b, c), (a, c, d))])


def bedding_columns(falls):
    skirt = [BED_ROUND * math.pi / 2 * i / 8 for i in range(1, 9)] + [BED_ROUND * math.pi / 2 + fall for fall in falls]
    side = [BED_CORE[0] + reach for reach in skirt]
    return [-x for x in reversed(side)] + list(BED_CORE[0] * np.sin(np.linspace(-1.2, 1.2, 15)) / math.sin(1.2)) + side, skirt


def bedding_corner(flat, skirt):
    x, y = flat.T
    past, beyond = np.abs(x) - BED_CORE[0], BED_CORE[1] - y
    both = (past > 1e-9) & (beyond > 1e-9)
    ring, step = np.maximum(past, beyond), np.minimum(past, beyond) / np.maximum(np.maximum(past, beyond), 1e-9)
    angle = np.where(past > beyond, step, 2 - step) * math.pi / 4
    turned = np.stack((np.sign(x) * (BED_CORE[0] + ring * np.cos(angle)), BED_CORE[1] - ring * np.sin(angle)), 1)
    return np.where(both[:, None], turned, flat)


def edge_loop(flat, faces):
    edges = {(int(f[k]), int(f[(k + 1) % 3])) for f in faces for k in range(3)}
    following = {a: b for a, b in edges if (b, a) not in edges}
    loop = [min(following)]
    while following[loop[-1]] != loop[0]:
        loop.append(following[loop[-1]])
    way = unit(np.roll(flat[loop], -1, 0) - flat[loop])
    outward = np.stack((way[:, 1], -way[:, 0]), 1)
    before = np.roll(outward, 1, 0)
    return np.array(loop), (outward + before) / (1 + (outward * before).sum(1, keepdims=True))


def fabric(flat, faces, rise, rim):
    loop, outward = edge_loop(flat, faces)
    places, rings = [bedding_place(flat, rise)], [loop]
    for reach, height in rim(flat[loop], rise[loop]):
        rings.append(np.arange(len(loop)) + sum(len(p) for p in places))
        places.append(bedding_place(flat[loop] + outward * np.reshape(reach, (-1, 1)), height))
    bands = [(a, b, np.roll(a, -1), np.roll(b, -1)) for a, b in zip(rings, rings[1:])]
    sides = [np.concatenate((np.stack((a, b, d), 1), np.stack((a, d, c), 1))) for a, b, c, d in bands]
    return Mesh(np.concatenate(places), np.concatenate([faces] + sides))


def rolled(low, high, steps):
    turns = [math.pi * k / steps for k in range(1, steps + 1)]
    return [((high - low) / 2 * math.sin(t), (high + low) / 2 + (high - low) / 2 * math.cos(t)) for t in turns]


def bedding():
    columns, skirt = bedding_columns(BED_FALLS)
    band, _ = bedding_columns(BED_FALLS[:3])
    flat, faces = grid(columns, [BED_CORE[1] - reach for reach in reversed(skirt)] + list(np.linspace(BED_CORE[1], CUFF[1] - 0.03, 18)))
    flat = bedding_corner(flat, skirt)
    pressed = smooth((flat[:, 1] - RUNNER[0] + 0.07) / 0.06) * smooth((RUNNER[1] + 0.07 - flat[:, 1]) / 0.06)
    duvet = fabric(flat, faces, DUVET - 0.007 * pressed, lambda at, rise: rolled(0, rise, 4) + [(-0.05, 0.0 * rise)])
    low = DUVET - 0.007 + GAP
    fold = 0.009
    runner = fabric(*grid(band, np.linspace(*RUNNER, 9)), np.full(len(band) * 9, low + 2 * fold), lambda at, rise: rolled(low + fold, low + 2 * fold, 3) + rolled(low, low + fold, 3))
    under = DUVET + GAP
    over = under + 0.011
    def turned(at, rise):
        head = (at[:, 1] > CUFF[1] - 1e-9) & (np.abs(at[:, 0]) < band[-1] - 1e-9)
        return [(np.where(head, *reach), np.where(head, *height)) for reach, height in (zip(*pair) for pair in zip(rolled(-0.002, over, 5), rolled(under, over, 5)))]
    cuff = fabric(*grid(band, np.linspace(*CUFF, 7)), np.full(len(band) * 7, over), turned)
    return duvet, runner, cuff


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
    duvet, runner, cuff = bedding()
    cloths = [("AccentFabric", runner), ("Sheet", cuff), ("PrimaryFabric", duvet)]
    return {"Bed": [("Wood", rest, 460, FURNITURE), ("PrimaryFabric", head, 500, CLOTH), ("Sheet", mattress, 188, FURNITURE)] + [(role, mesh, len(mesh.faces), CLOTH) for role, mesh in cloths]}


def cushion(across, along):
    ways = [np.sin(np.linspace(-math.pi / 2, math.pi / 2, count + 1)) for count in (across, along)]
    flat, faces = grid(*ways)
    u, v = flat.T
    pull = 0.045 * np.abs(u * v) ** 5
    full = np.maximum((1 - u * u) * (1 - v * v), 0) ** 0.5
    crease = 1 + 0.09 * np.sin(5 * u - 2.3 * v) * np.abs(u) ** 3 + 0.07 * np.sin(6 * v + 1.9 * u) * np.abs(v) ** 3
    x, y = u * (1 - 0.05 * (1 - v * v) - pull), v * (1 - 0.07 * (1 - u * u) - pull)
    top, bottom = (np.stack((0.35 * x, 0.25 * y, side * 0.09 * full * crease), 1) for side in (1, -1))
    seam = (np.abs(u) > 1 - 1e-9) | (np.abs(v) > 1 - 1e-9)
    under = np.where(seam, np.arange(len(flat)), np.arange(len(flat)) + len(flat))
    return Mesh(np.concatenate((top, bottom)), np.concatenate((faces, under[faces[:, ::-1]])))


def pillows(folder):
    rest = cushion(18, 14)
    throw = aligned(opened(poly_haven(folder, "throw_pillows_01"))["throw_pillows_01_pillow02"])
    return {"BedPillow": [("Sheet", rest, len(rest.faces), CLOTH)], "ThrowPillow": [("AccentFabric", throw.moved(lambda p: p[:, [0, 2, 1]]), 800, CLOTH)]}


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
