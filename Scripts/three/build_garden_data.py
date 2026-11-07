"""Builds the whole-garden sample data from the model dumps made by dump_models.py.

Geometry stays exactly as modelled. Faces are only grouped into colour parts, and every vertex gets a 0..1 gradient
coordinate. Everything is placed where Scripts/ue/build_garden.py places it in the merged level; UE (x, y, z) is (x, z, y) here.
Usage: python build_garden_data.py <dump folder> <output folder>
"""
import base64
import json
import math
import os
import random
import re
import sys

import numpy as np

dump, out = sys.argv[1:3]

WIND = (
    (r"^Plane$", "ground"), (r"^Plane_001$", "path"), (r"^Sphere_(00[2-6]|011|012)$", "stone"), (r"^Cylinder_029$", "rock"),
    (r"^PIN_XIU", "pine"), (r"^Cylinder_(004|007|010|015)$", "pedestal"), (r"^Cone", "hub"), (r"^Circle(_0(0[0-9]|1[0-5]))?$", "blade"),
    (r"^Cylinder(_0(0[1-3]|0[56]|0[89]|1[1-4]|1[6-9]))?$", "disc"), (r"^Cylinder_02[0-7]$", "rope"), (r"^gongmen", "gate"),
    (r"^Cube_0(0[1-7]|1[0-6]|19|2[0-5])$", "gateCube"), (r"^Cube_0(08|09|17|18|26|27)$", "gateFoot"), (r"^Cube_0(28|30|32|34)$", "lamp"),
    (r"^(Cube_0(29|31|33|35)|Torus.*|Circle_0(16|19|23))$", "gold"), (r"^Plane_00[246]$", "crystal"), (r"^Sphere(_001|_007)?$", "bowl"),
    (r"^Circle_0(17|21|24)$", "ring"), (r"^(Icosphere.*|Circle_0(18|22|25))$", "chrome"), (r"^Plane_00[357]$", "charm"),
)


def face_data(W, I):
    a, b, c = W[I[:, 0]], W[I[:, 1]], W[I[:, 2]]
    cross = np.cross(b - a, c - a)
    area = np.linalg.norm(cross, axis=1) + 1e-9
    return (a + b + c) / 3, cross / area[:, None], area


def islands(n_verts, I):
    """Faces connected through shared vertices; hard edges keep separate vertices, so each island is one smooth surface."""
    parent = list(range(n_verts))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    for a, b, c in I:
        ra = find(int(a))
        parent[find(int(b))] = ra
        parent[find(int(c))] = ra
    return np.array([find(int(t[0])) for t in I])


def split_pine(W, I):
    """Trunk, root mound and leaves. The tree is one continuous mesh, so the trunk is found by shape: its walls face
    outward from one vertical line, while leaves point every which way."""
    cen, n, area = face_data(W, I)
    y0, y1 = W[:, 1].min(), W[:, 1].max()
    size = y1 - y0
    h = (cen[:, 1] - y0) / size
    slices = 36
    index = np.clip((h * slices).astype(int), 0, slices - 1)
    horizontal = n[:, [0, 2]]
    length = np.linalg.norm(horizontal, axis=1) + 1e-9
    walls = np.abs(n[:, 1]) < 0.5
    centres = np.zeros((slices, 2))
    radii = np.zeros(slices)
    centre = np.average(cen[h < 0.25][:, [0, 2]], axis=0, weights=area[h < 0.25])
    for k in range(slices):
        s = (index == k) & walls
        if s.sum() < 6:
            centres[k], radii[k] = centre, radii[k - 1] if k else 0.03 * size
            continue
        pts = cen[s][:, [0, 2]]
        dirs = horizontal[s] / length[s][:, None]
        reach = 0.09 * size if k < slices * 0.15 else 0.05 * size
        for _ in range(8):
            d = np.linalg.norm(pts - centre, axis=1)
            w = area[s] * np.exp(-(d / reach) ** 2)
            # Least-squares point closest to all the normal lines.
            A = np.zeros((2, 2))
            B = np.zeros(2)
            for pt, di, wi in zip(pts, dirs, w):
                m = np.eye(2) - np.outer(di, di)
                A += wi * m
                B += wi * m @ pt
            if np.linalg.det(A) > 1e-9:
                found = np.linalg.solve(A, B)
                if np.linalg.norm(found - centre) < 0.08 * size:
                    centre = found
        d = np.linalg.norm(pts - centre, axis=1)
        toward = np.abs(((pts - centre) / (d[:, None] + 1e-6) * dirs).sum(1))
        good = (toward > 0.8) & (d < reach * 1.4)
        radii[k] = np.median(d[good]) if good.sum() >= 4 else (radii[k - 1] if k else 0.03 * size)
        centres[k] = centre
    # Smooth out single bad slices.
    for k in range(slices):
        lo, hi = max(k - 2, 0), min(k + 3, slices)
        centres[k] = np.median(centres[lo:hi], axis=0)
    smooth_r = np.array([np.median(radii[max(k - 2, 0):min(k + 3, slices)]) for k in range(slices)])
    # The root flare stays close to the trunk; the mound around it is separate.
    smooth_r[:6] = np.minimum(smooth_r[:6], smooth_r[6] * 1.9)
    r = np.linalg.norm(cen[:, [0, 2]] - centres[index], axis=1)
    toward = np.abs(((cen[:, [0, 2]] - centres[index]) / (r[:, None] + 1e-6) * (horizontal / length[:, None])).sum(1))
    limit = smooth_r[index] * 1.3
    # Near the top, leaves crowd the thin trunk, so only clearly outward-facing walls count there.
    trunk = (r < limit) & (h < 0.82) & ((toward > 0.45) & walls | ((r < limit * 0.55) & (h < 0.6)))
    names = np.full(len(I), "pineLeaf", dtype=object)
    names[trunk] = "pineTrunk"
    names[(h < 0.1) & ~trunk] = "pineRoot"
    print("  pine axis x", centres[::9, 0].round(0), "z", centres[::9, 1].round(0), "radius", smooth_r[::9].round(0), "trunk tris", int(trunk.sum()))
    return names


def split_disc(W, I):
    """The large flat cap on each side is the centre; everything around it is the ring."""
    ids = islands(int(I.max()) + 1, I)
    found, counts = np.unique(ids, return_counts=True)
    caps = found[counts == counts.max()]
    return np.where(np.isin(ids, caps), "discCentre", "discRing").astype(object)


def split_blade(W, I, P):
    """The round head and the arm reaching for the hub. The head is the largest flat face."""
    cen, n, area = face_data(W, I)
    long_axis = int(np.argmax(np.ptp(W, axis=0)))
    flat = np.abs(n[:, int(np.argmin(np.ptp(W, axis=0)))]) > 0.95
    side = cen[flat, long_axis]
    weights = area[flat]
    # The flat faces of the head outweigh the arm's, so their weighted centre lies inside the head.
    head_centre = np.average(side, weights=weights)
    head_radius = np.ptp(W[:, 3 - long_axis - int(np.argmin(np.ptp(W, axis=0)))]) * 0.56
    return np.where(np.abs(cen[:, long_axis] - head_centre) < head_radius, "bladeHead", "bladeArm").astype(object)


def split_pedestal(W, I):
    cen, n, _ = face_data(W, I)
    upper = cen[:, 1] > (W[:, 1].min() + W[:, 1].max()) / 2
    return np.where(upper & (np.abs(n[:, 1]) > 0.75), "pedestalTop", "pedestalSide").astype(object)


def split_gate(W, I):
    cen, _, _ = face_data(W, I)
    f = (cen[:, 1] - W[:, 1].min()) / np.ptp(W[:, 1])
    return np.where(f > 0.62, "gateBeam", "gatePillar").astype(object)


def split_cube(W, I):
    """A block with a recessed face: the frame around the recess is several small faces pointing the same way as it,
    so the recess is the largest face in the direction shared by the most faces."""
    _, n, area = face_data(W, I)
    names = np.full(len(I), "gateCubeFrame", dtype=object)
    shared = [(n @ n[i] > 0.97) for i in range(len(I))]
    best = int(np.argmax([s.sum() for s in shared]))
    for side in (shared[best], n @ n[best] < -0.97):
        if side.any():
            names[side & (area > area[side].max() * 0.5)] = "gateCubeCentre"
    return names


def split_bowl(W, I):
    cen, _, _ = face_data(W, I)
    f = (cen[:, 1] - W[:, 1].min()) / np.ptp(W[:, 1])
    return np.where(f < 0.13, "bowlRim", "bowl").astype(object)


def gradient(base, part, W):
    """0..1 coordinate along which a part's two colours blend."""
    mid = (W.min(0) + W.max(0)) / 2
    if base in ("disc", "water", "woodLawn", "pondBed"):
        thin = int(np.argmin(np.ptp(W, axis=0)))
        p = [i for i in range(3) if i != thin]
        t = np.hypot(W[:, p[0]] - mid[p[0]], W[:, p[1]] - mid[p[1]])
    elif base in ("blade", "path", "woodPath", "boardwalk", "entryRamp"):
        long_axis = int(np.argmax(np.ptp(W, axis=0)))
        t = W[:, long_axis]
    elif part == "pineLeaf":
        ny = (W[:, 1] - W[:, 1].min()) / max(np.ptp(W[:, 1]), 1e-6)
        rr = np.hypot(W[:, 0] - mid[0], W[:, 2] - mid[2])
        t = ny * 0.55 + rr / max(rr.max(), 1e-6) * 0.45
    else:
        t = W[:, 1]
    span = np.ptp(t)
    return (t - t.min()) / span if span > 1e-6 else np.full(len(t), 0.5)



WOOD = (
    (r"^Circle$", "woodLawn"), (r"^Plane_01[3-6]$", "woodLawn"), (r"^Plane(_00[235679]|_010)?$", "woodPath"),
    (r"^Cube_0(18|21|24|27)$", "woodCliff"), (r"^Cube(_0(17|19|20|22|23|25|26))?$", "woodRamp"), (r"^Sphere_00[1345]$", "woodMound"),
    (r"^Cylinder_00[1-8]$", "woodStand"), (r"^(Circle_00[12]|Plane_00[48]|Plane_001|Plane_011)$", "woodCentre"),
    (r"^(Cylinder_009|Cylinder_010)$", "woodColumn"), (r"^Plane_012$", "woodCrystal"), (r"^Sphere_002$", "woodBell"),
    (r"^Circle_0(18|19|20)$", "woodHalo"), (r"^Cube_0(01|03|05|07|09|11|13|15)$", "woodLampCap"), (r"^Cube_0(02|04|06|08|10|12|14|16)$", "woodLampPost"),
    (r"^Circle_0\d\d$", "fallenLeaf"), (r"^(树|Tree|FBXASC230)", "tree"),
)
WATER = (
    (r"^Cylinder_004$", "water"), (r"^size$", "pondBed"), (r"^Circle_001$", "pondRim"), (r"^Cube_001$", "entryRamp"),
    (r"^Plane_00[12]$", "boardwalk"), (r"^Cube(_0(32|33|34|35|36|49|50|51|52))?$", "boardPost"),
    (r"^Cube_04[123]$", "islandStep"), (r"^Cube_011$", "islandTop"), (r"^Cube_0(45|53)$", "diverter"),
    (r"^Circle_0(04|05|07|08|09|11|12|14|23|24|25|26|27|28|30|31)$", "lotus"), (r"^Circle_0(06|10|13|16|17|21|22|29)$", "bigLeaf"),
    (r"^Cube_0(02|09|12|18|24|27|30)$", "lantern"), (r"^Cube_0(03|04|08|10|13|17|19|20|21|22|23|25|26|28|29|31|37|38|39|40|44)$", "stem"),
    (r"^Cube_0(05|06|07|14|15|16)$", "bankBoard"), (r"^Cylinder(_001)?$", "bankIsle"), (r"^Cylinder_00[56]$", "pillarCore"),
    (r"^Sphere_001$", "fountainBasin"), (r"^(Cylinder_00[37]|Plane_003|Sphere_002)$", "fountainColumn"), (r"^Circle_0(18|19|20)$", "fountainHalo"),
    (r"^(Circle|Circle_00[23]|Circle_015|Sphere)$", "canopy"),
)


def court_matrix(yaw, ox, oy, oz):
    """Row-vector matrix for a court placed in the level; arguments are in UE axes."""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return np.array([[c, 0, s, 0], [0, 1, 0, 0], [-s, 0, c, 0], [ox, oz, oy, 1.0]])


def uniform(k, x=0.0, y=0.0, z=0.0):
    return np.array([[k, 0, 0, 0], [0, k, 0, 0], [0, 0, k, 0], [x, y, z, 1.0]])


T_WIND = court_matrix(90, -5805, 145, 650)
T_WOOD = court_matrix(0, 0, -6000, 322)
T_WATER = court_matrix(-90, 5333, -42, 22)
LOTUS_SPOTS = [(-370, -384, 230), (-595, -466, 330), (-820, -549, 430), (815, -265, 230), (1020, -135, 330), (965, 110, 430)]


def part_of(table, label):
    for pattern, name in table:
        if re.match(pattern, label):
            return name
    raise SystemExit("no colour part for " + label)


def split_stand(W, I):
    cen, n, _ = face_data(W, I)
    upper = cen[:, 1] > (W[:, 1].min() + W[:, 1].max()) / 2
    return np.where(upper & (np.abs(n[:, 1]) > 0.7), "woodStandTop", "woodStandSide").astype(object)


def split_tree(W, I):
    """The tree shares its structure with the wind court's pine, so the same search finds its trunk."""
    names = split_pine(W, I)
    return np.array([{"pineLeaf": "treeLeaf", "pineTrunk": "treeTrunk", "pineRoot": "treeRoot"}[x] for x in names], dtype=object)


def split_tower(W, I):
    """Each separate piece keeps one colour, chosen by where it sits on the tower."""
    ids = islands(int(I.max()) + 1, I)
    cen, _, _ = face_data(W, I)
    y0, size = W[:, 1].min(), np.ptp(W[:, 1])
    radius = np.ptp(W[:, 0])
    names = np.empty(len(I), dtype=object)
    for found in np.unique(ids):
        s = ids == found
        h = (cen[s, 1].mean() - y0) / size
        span = np.ptp(cen[s, 1]) / size
        r = np.hypot(cen[s, 0], cen[s, 2]).max() / radius
        if h < 0.11:
            names[s] = "towerBase"
        elif span < 0.06 and r > 0.55:
            names[s] = "towerGear"
        elif h > 0.72:
            names[s] = "towerTop"
        elif span < 0.06:
            names[s] = "towerTrim"
        else:
            names[s] = "towerBody"
    return names


def split_by_height(low, high, cut):
    """Separate pieces go by where they sit; a single piece is cut at that height."""

    def split(W, I):
        ids = islands(int(I.max()) + 1, I)
        cen, _, _ = face_data(W, I)
        y0, size = W[:, 1].min(), np.ptp(W[:, 1])
        h = (cen[:, 1] - y0) / size
        found = np.unique(ids)
        names = np.empty(len(I), dtype=object)
        if len(found) == 1:
            names[:] = np.where(h < cut, low, high)
            return names
        for piece in found:
            s = ids == piece
            names[s] = low if h[s].mean() < cut else high
        return names

    return split


def split_mushroom(W, I):
    """The model stands on a flat square; it takes the ground's colour so it does not show as a pale plate."""
    names = split_by_height("propMushroomStem", "propMushroomCap", 0.45)(W, I)
    ids = islands(int(I.max()) + 1, I)
    size = np.ptp(W[:, 1])
    cen, n, _ = face_data(W, I)
    for piece in np.unique(ids):
        s = ids == piece
        if np.ptp(cen[s, 1]) < size * 0.02 and cen[s, 1].mean() < W[:, 1].min() + size * 0.1 and np.abs(n[s, 1]).min() > 0.95:
            names[s] = "propMushroomBase"
    return names


def split_plant_pine(W, I):
    names = split_pine(W, I)
    return np.array([{"pineLeaf": "plantPineLeaf", "pineTrunk": "plantPineTrunk", "pineRoot": "plantPineTrunk"}[x] for x in names], dtype=object)


SPLITS = {"plantRound": split_by_height("plantRoundTrunk", "plantRoundCrown", 0.3), "plantPine": split_plant_pine,
          "propMushroom": split_mushroom,
          "pine": split_pine, "disc": split_disc, "pedestal": split_pedestal, "gate": split_gate, "gateCube": split_cube, "bowl": split_bowl,
          "woodStand": split_stand, "tree": split_tree, "tower": split_tower}


# Stray pieces in the wood court file that the level does not use.
UNUSED = re.compile(r"Model_Cloth|Object69")


def fit_to_level(source, spots):
    """Matrices that fit a whole model into boxes measured in the level: (x, y, bottom, top, yaw) in UE axes."""
    meta = json.load(open(f"{dump}/{source}.json"))
    raw = open(f"{dump}/{source}.raw", "rb").read()
    off, world = 0, []
    for m in meta["meshes"]:
        P = np.frombuffer(raw, "<f4", m["verts"] * 3, off).reshape(-1, 3)
        off += m["verts"] * 24 + m["idx"] * 4
        for inst in m["instances"]:
            world.append((np.c_[P, np.ones(len(P))] @ np.array(inst["m"]).reshape(4, 4)))
    W = np.concatenate(world)
    fits = []
    for x, y, bottom, top, yaw in spots:
        turned = W @ court_matrix(yaw, 0, 0, 0)
        lo, hi = turned.min(0), turned.max(0)
        k = (top - bottom) / (hi[1] - lo[1])
        fits.append(court_matrix(yaw, 0, 0, 0) @ uniform(1, -(lo[0] + hi[0]) / 2, -lo[1], -(lo[2] + hi[2]) / 2) @ uniform(k) @ uniform(1, x, bottom, y))
    return fits


# World-space surfaces of everything placed, for the ground and water maps. Foliage crowns are too high and too airy to block ground cover.
SURFACES = []
PORT = {}
NOT_OBSTACLES = {"pineLeaf", "treeLeaf", "canopy", "curtain", "water", "pondBed", "bigLeaf", "woodHalo", "fountainHalo", "rope", "bowl", "bowlRim", "ring", "charm", "chrome", "gold", "crystal"}


def build(name, source, table, placement, extra_instances=None, fits=None, base_count=None):
    """Writes one model's geometry to its own data file and returns its meshes."""
    meta = json.load(open(f"{dump}/{source}.json"))
    raw = open(f"{dump}/{source}.raw", "rb").read()
    chunks, meshes, off, pos = [], [], 0, 0

    def push(array):
        nonlocal pos
        data = array.tobytes()
        pad = (-len(data)) % 4
        chunks.append(data + b"\0" * pad)
        at = pos
        pos += len(data) + pad
        return at

    for m in meta["meshes"]:
        nv, ni = m["verts"], m["idx"]
        P = np.frombuffer(raw, "<f4", nv * 3, off).reshape(-1, 3)
        off += nv * 12
        N = np.frombuffer(raw, "<f4", nv * 3, off).reshape(-1, 3)
        off += nv * 12
        I = np.frombuffer(raw, "<u4", ni, off).reshape(-1, 3)
        off += ni * 4
        groups = {}
        for inst in m["instances"]:
            if not UNUSED.search(inst["label"]):
                groups.setdefault(part_of(table, inst["label"]), []).append(inst)
        for base, instances in groups.items():
            M0 = np.array(instances[0]["m"]).reshape(4, 4)
            W = (np.c_[P, np.ones(nv)] @ M0)[:, :3]
            names = (SPLITS[base](W, I) if base in SPLITS else np.full(len(I), base, dtype=object)) if base != "blade" else split_blade(W, I, P)
            matrices = [np.array(i["m"]).reshape(4, 4) for i in instances]
            if fits:
                matrices = [M @ fit for fit in fits for M in matrices]
            if extra_instances:
                matrices += extra_instances(instances, W)
            for part in sorted(set(names)):
                tris = I[names == part]
                used, remap = np.unique(tris, return_inverse=True)
                remap = remap.reshape(-1, 3).astype("<u4")
                grad = (gradient(base, part, W[used]) * 255).round().astype("u1")
                normals = (np.clip(N[used], -1, 1) * 32767).round().astype("<i2")
                wide = len(used) >= 65536
                entry = {"part": part, "verts": len(used), "idx": int(remap.size), "wide": wide,
                         "pos": push(P[used].astype("<f4")), "nor": push(normals), "grad": push(grad),
                         "ind": push(remap if wide else remap.astype("<u2")),
                         "instances": [[round(float(x), 4) for x in (M @ placement).ravel()] for M in matrices]}
                if base_count is not None:
                    entry["baseCount"] = base_count
                meshes.append(entry)
                # For the UE port: which part each face of each placed model belongs to, in level coordinates.
                for inst_index, M in enumerate(matrices[:len(instances)]):
                    label = instances[inst_index]["label"] if not fits else f"{name}#{inst_index}"
                    PORT.setdefault(f"{name}/{label}", []).append((part, (np.c_[P[used], np.ones(len(used))] @ (M @ placement))[:, :3].astype("<f4"), remap.copy(), grad.copy()))
                if not fits and part not in {"pineLeaf", "treeLeaf", "canopy"}:
                    local = np.c_[P[used], np.ones(len(used))]
                    for M in matrices:
                        SURFACES.append((part, (local @ (M @ placement))[:, :3].astype("<f4"), remap))
    with open(f"{out}/garden_{name}.b64.txt", "wb") as fh:
        fh.write(base64.b64encode(b"".join(chunks)))
    print(name, "meshes", len(meshes), "MB", round(pos / 1e6, 2), "tris", sum(x["idx"] for x in meshes) // 3)
    return {"file": f"data/garden_{name}.b64.txt", "meshes": meshes}


def lotus_stairs(instances, W):
    """The six rising leaves wear the shape of leaf Circle_027, fitted to the 110 cm float radius with the top on the walking surface."""
    if not any(i["label"] == "Circle_027" for i in instances):
        return []
    leaf = next(i for i in instances if i["label"] == "Circle_027")
    M = np.array(leaf["m"]).reshape(4, 4)
    meta = json.load(open(f"{dump}/jingshui.json"))
    off = 0
    raw = open(f"{dump}/jingshui.raw", "rb").read()
    for m in meta["meshes"]:
        nv = m["verts"]
        if any(i["label"] == "Circle_027" for i in m["instances"]):
            P = np.frombuffer(raw, "<f4", nv * 3, off).reshape(-1, 3)
            break
        off += nv * 24 + m["idx"] * 4
    W27 = (np.c_[P, np.ones(len(P))] @ M)[:, :3]
    lo, hi = W27.min(0), W27.max(0)
    k = 110.0 / (max(hi[0] - lo[0], hi[2] - lo[2]) / 2)
    cx, cz = (lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2
    result = []
    for x, y, top in LOTUS_SPOTS:
        result.append(M @ uniform(1, -cx, -hi[1], -cz) @ uniform(k) @ uniform(1, x, top, y))
    return result


def road(part, a, b, width=420.0):
    """Same placeholder walkway as road() in build_garden.py; a and b are UE points on its top surface."""
    dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    flat = math.hypot(dx, dy)
    length = math.hypot(flat, dz)
    X = np.array([dx, dz, dy]) / length
    Z = np.array([-dy, 0.0, dx]) / flat
    Y = np.cross(Z, X)
    thick = 20.0
    centre = np.array([(a[0] + b[0]) / 2, (a[2] + b[2]) / 2 - thick / 2, (a[1] + b[1]) / 2])
    rows = np.zeros((4, 4))
    rows[0, :3], rows[1, :3], rows[2, :3] = X * length, Y * thick, Z * width
    rows[3, :3] = centre
    rows[3, 3] = 1
    return {"part": part, "shape": "box", "m": [round(float(x), 4) for x in rows.ravel()]}


def box(part, at, size):
    """at is the UE centre; size is in UE axes."""
    return {"part": part, "shape": "box", "m": [size[0], 0, 0, 0, 0, size[2], 0, 0, 0, 0, size[1], 0, at[0], at[2], at[1], 1]}


def cyl(part, at, radius, height, shape="cyl"):
    """at is the UE centre."""
    return {"part": part, "shape": shape, "m": [radius, 0, 0, 0, 0, height, 0, 0, 0, 0, radius, 0, at[0], at[2], at[1], 1]}


def disc_top(part, x, y, top, radius):
    return {"part": part, "shape": "disc", "m": [radius, 0, 0, 0, 0, 1, 0, 0, 0, 0, radius, 0, x, top, y, 1]}


def on(T, x, y, z):
    """UE position of a court point."""
    p = np.array([x, z, y, 1.0]) @ T
    return (float(p[0]), float(p[2]), float(p[1]))


HUB_TOP, HUB_RADIUS = 800.0, 1300.0
RING = {"S": (0, 3000, 120), "SW": (-2300, 2200, 380), "W": (-3000, -700, 650), "NW": (-2300, -2300, 500),
        "N": (0, -3000, 330), "NE": (2300, -2300, 180), "E": (3000, 0, 30), "SE": (2300, 2200, 70)}
ORDER = ["S", "SW", "W", "NW", "N", "NE", "E", "SE"]
prims = [cyl("hubSide", (0, 0, HUB_TOP - 450), HUB_RADIUS, 900, "tube"), disc_top("hubTop", 0, 0, HUB_TOP, HUB_RADIUS)]
for i, k in enumerate(ORDER):
    prims.append(road("road", RING[k], RING[ORDER[(i + 1) % 8]]))
    prims.append(cyl("roadNode", (RING[k][0], RING[k][1], RING[k][2] - 15), 280, 30))
for k in ("S", "W", "N", "E"):
    x, y, _ = RING[k]
    d = math.hypot(x, y)
    prims.append(road("rampRoad", RING[k], (x / d * (HUB_RADIUS - 20), y / d * (HUB_RADIUS - 20), HUB_TOP)))


def path(part, points):
    for i in range(len(points) - 1):
        prims.append(road(part, points[i], points[i + 1]))
    for p in points[1:-1]:
        prims.append(cyl("roadNode", (p[0], p[1], p[2] - 15), 220, 30))


path("road", [RING["W"], on(T_WIND, -445, -2200, 5)])
path("road", [RING["N"], (-950, -3000, 330), (-950, -4300, 328), on(T_WOOD, -700, 1570, 3)])
path("road", [on(T_WOOD, 640, 1560, 3), (950, -4300, 328), (950, -3000, 300), (950, -2711, 268)])
path("road", [RING["E"], on(T_WATER, -42, -2030, 4)])
path("road", [on(T_WIND, 320, 1570, 0), (-7450, 2000, 600), RING["SW"]])
prims.append(road("bridge", (0, 5500, 120), RING["S"], 520.0))
prims += [box("arch", (-335, 4200, 320), (70, 80, 400)), box("arch", (335, 4200, 320), (70, 80, 400)), box("archTop", (0, 4200, 555), (740, 80, 70))]
# Delivery slots, in the same order as build_garden.py: wind, wood, water.
for part, x in (("slotWind", -320), ("slotWood", 0), ("slotWater", 320)):
    prims.append(cyl(part, (x, 780, HUB_TOP + 40), 60, 80))
# Bell rings by voice: base, wind, wood, water.
for index, (h, r) in enumerate(((850, 880), (1200, 640), (1750, 620), (2300, 460))):
    turn = math.radians((1 if index % 2 == 0 else -1) * 0 + index * 70)
    lean = math.radians(7)
    c, s, cl, sl = math.cos(turn), math.sin(turn), math.cos(lean), math.sin(lean)
    Rt = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    Rl = np.array([[1, 0, 0], [0, cl, sl], [0, -sl, cl]])
    R = Rl @ Rt
    m = np.zeros((4, 4))
    m[:3, :3] = R * r
    m[3] = [0, HUB_TOP + h, 0, 1]
    prims.append({"part": ["ringBase", "ringWind", "ringWood", "ringWater"][index], "shape": "ring", "m": [round(float(x), 4) for x in m.ravel()]})
# Water court: resonance pillars, lowered curtains and the landing, at their level positions.
for x, y, base in ((4681, 1060, 319), (5659, -1169, 245)):
    prims.append(cyl("pillar", (x, y, base + 250), 45, 500))
prims += [cyl("curtain", (4681, 1060, 272), 270, 300), cyl("curtain", (5659, -1169, 272), 240, 300)]
prims.append(cyl("landing", on(T_WATER, -40, -1560, 126), 450, 10))
prims.append({"part": "tutorial", "shape": "ball", "m": [15, 0, 0, 0, 0, 15, 0, 0, 0, 0, 15, 0, 0, 200, 3300, 1]})

# The tower model is fitted to 3000 cm tall on the terrace, as the tower actor does.
tower_meta = json.load(open(f"{dump}/tower.json"))
tower_raw = np.frombuffer(open(f"{dump}/tower.raw", "rb").read(), "<f4", tower_meta["meshes"][0]["verts"] * 3).reshape(-1, 3)
tower_low, tower_high = tower_raw[:, 1].min(), tower_raw[:, 1].max()
T_TOWER = uniform(3000.0 / (tower_high - tower_low), 0, HUB_TOP - tower_low * 3000.0 / (tower_high - tower_low), 0)

veg = json.load(open(f"{out}/wind_veg.json", encoding="utf-8"))
courts = [
    build("wind", "fengling", WIND, T_WIND),
    build("wood", "luoye", WOOD, T_WOOD),
    build("water", "jingshui", WATER, T_WATER, lotus_stairs),
    build("tower", "tower", ((r".*", "tower"),), T_TOWER),
]


# ---------------------------------------------------------------- Ground and water maps
def prim_surfaces():
    """Plain shapes join the maps: the terrace top as ground, walkways and slots as things ground cover must avoid."""
    n = 48
    ring = np.array([[math.cos(i * 2 * math.pi / n) * HUB_RADIUS, HUB_TOP, math.sin(i * 2 * math.pi / n) * HUB_RADIUS] for i in range(n)] + [[0, HUB_TOP, 0]], "<f4")
    SURFACES.append(("hubTop", ring, np.array([[i, (i + 1) % n, n] for i in range(n)], "<u4")))
    corners = np.array([[x, 0.5, z, 1] for x, z in ((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5))])
    for item in prims:
        if item["shape"] in ("box", "cyl") and item["part"] not in ("arch", "archTop", "curtain", "pillar"):
            top = (corners @ np.array(item["m"]).reshape(4, 4))[:, :3].astype("<f4")
            SURFACES.append((item["part"], top, np.array([[0, 1, 2], [0, 2, 3]], "<u4")))


prim_surfaces()


def fill(cells, W, I, x0, z0, cell, w, h, on_cell, on_wall=None):
    """Calls on_cell(j, i, y) for each grid cell a triangle covers. A wall has no single height, so on_wall gets its span."""
    for a, b, c in I:
        pa, pb, pc = W[a], W[b], W[c]
        i0 = max(int((min(pa[0], pb[0], pc[0]) - x0) // cell), 0)
        i1 = min(int((max(pa[0], pb[0], pc[0]) - x0) // cell) + 1, w)
        j0 = max(int((min(pa[2], pb[2], pc[2]) - z0) // cell), 0)
        j1 = min(int((max(pa[2], pb[2], pc[2]) - z0) // cell) + 1, h)
        if i0 >= i1 or j0 >= j1:
            continue
        d = (pb[2] - pc[2]) * (pa[0] - pc[0]) + (pc[0] - pb[0]) * (pa[2] - pc[2])
        if abs(d) < cell * cell * 0.05:
            # A wall seen from above is a line, not the whole box around it.
            for u, v in ((pa, pb), (pb, pc), (pc, pa)):
                steps = max(int(max(abs(u[0] - v[0]), abs(u[2] - v[2])) / cell) + 1, 1)
                for k in range(steps + 1):
                    t = k / steps
                    i = int((u[0] + (v[0] - u[0]) * t - x0) // cell)
                    j = int((u[2] + (v[2] - u[2]) * t - z0) // cell)
                    if 0 <= i < w and 0 <= j < h:
                        if on_wall:
                            on_wall(j, i, min(pa[1], pb[1], pc[1]), max(pa[1], pb[1], pc[1]))
                        else:
                            on_cell(j, i, u[1] + (v[1] - u[1]) * t)
            continue
        small = i1 - i0 <= 1 or j1 - j0 <= 1
        for j in range(j0, j1):
            z = z0 + (j + .5) * cell
            for i in range(i0, i1):
                x = x0 + (i + .5) * cell
                l1 = ((pb[2] - pc[2]) * (x - pc[0]) + (pc[0] - pb[0]) * (z - pc[2])) / d
                l2 = ((pc[2] - pa[2]) * (x - pc[0]) + (pa[0] - pc[0]) * (z - pc[2])) / d
                l3 = 1 - l1 - l2
                margin = 0.5 if small else 0.0
                if l1 >= -margin and l2 >= -margin and l3 >= -margin:
                    on_cell(j, i, l1 * pa[1] + l2 * pb[1] + l3 * pc[1])


def b64(array):
    return base64.b64encode(array.tobytes()).decode("ascii")


def ground_map(name, parts, cell=20):
    """Height of each ground cell and which part it belongs to; 0 means something stands there, so nothing grows."""
    mine = [x for x in SURFACES if x[0] in parts]
    lo = np.min([x[1].min(0) for x in mine], axis=0)
    hi = np.max([x[1].max(0) for x in mine], axis=0)
    x0, z0 = float(lo[0]), float(lo[2])
    w, h = int((hi[0] - x0) // cell) + 1, int((hi[2] - z0) // cell) + 1
    height = np.full((h, w), -1e5, "<f4")
    owner = np.zeros((h, w), "u1")
    for part, W, I in mine:
        number = parts.index(part) + 1

        def ground(j, i, y):
            if y > height[j, i]:
                height[j, i] = y
                owner[j, i] = number

        fill(None, W, I, x0, z0, cell, w, h, ground)
    blocked = np.zeros((h, w), bool)

    def obstacle(j, i, y):
        if height[j, i] - 8 < y < height[j, i] + 260:
            blocked[j, i] = True

    def obstacle_wall(j, i, low, high):
        if low < height[j, i] + 260 and high > height[j, i] - 8:
            blocked[j, i] = True

    for part, W, I in SURFACES:
        if part in parts or part in NOT_OBSTACLES:
            continue
        if W[:, 0].max() < x0 or W[:, 0].min() > hi[0] or W[:, 2].max() < z0 or W[:, 2].min() > hi[2]:
            continue
        fill(None, W, I, x0, z0, cell, w, h, obstacle, obstacle_wall)
    wide = blocked.copy()
    wide[1:, :] |= blocked[:-1, :]
    wide[:-1, :] |= blocked[1:, :]
    wide[:, 1:] |= blocked[:, :-1]
    wide[:, :-1] |= blocked[:, 1:]
    owner[wide] = 0
    print(name, "ground cells", w, h, "open", int((owner > 0).sum()), "blocked", int(wide.sum()))
    return {"name": name, "parts": parts, "x0": x0, "z0": z0, "cell": cell, "w": w, "h": h, "height": height, "owner": owner}


GROUND = [ground_map("wind", ["ground"]), ground_map("wood", ["woodLawn", "woodMound"]), ground_map("hub", ["hubTop"])]


def water_map(size=256):
    """Distance in centimetres from each water cell to the nearest thing standing in the water."""
    surface = next(x for x in SURFACES if x[0] == "water")[1]
    lo, hi = surface.min(0), surface.max(0)
    y = float(surface[:, 1].max())
    cx, cz = float(lo[0] + hi[0]) / 2, float(lo[2] + hi[2]) / 2
    radius = float(max(hi[0] - lo[0], hi[2] - lo[2])) / 2
    x0, z0, span = cx - radius, cz - radius, radius * 2
    cell = span / size
    solid = np.zeros((size, size), bool)

    # Only what breaks the surface counts; parts of the model below the water make no foam.
    def mark(j, i, height):
        if y - 4 < height < y + 42:
            solid[j, i] = True

    def mark_wall(j, i, low, high):
        if low < y + 4 and high > y - 4:
            solid[j, i] = True

    for part, W, I in SURFACES:
        if part in ("water", "pondBed", "canopy", "curtain", "pillar"):
            continue
        if W[:, 0].max() < x0 or W[:, 0].min() > x0 + span or W[:, 2].max() < z0 or W[:, 2].min() > z0 + span:
            continue
        fill(None, W, I, x0, z0, cell, size, size, mark, mark_wall)
    # Two-pass chamfer distance, good enough for soft foam bands.
    far = 1e6
    d = np.where(solid, 0.0, far)
    d = d.tolist()
    a, b = 1.0, 1.4142
    for j in range(size):
        row = d[j]
        for i in range(size):
            v = row[i]
            if i:
                v = min(v, row[i - 1] + a)
            if j:
                up = d[j - 1]
                v = min(v, up[i] + a)
                if i:
                    v = min(v, up[i - 1] + b)
                if i < size - 1:
                    v = min(v, up[i + 1] + b)
            row[i] = v
    for j in range(size - 1, -1, -1):
        row = d[j]
        for i in range(size - 1, -1, -1):
            v = row[i]
            if i < size - 1:
                v = min(v, row[i + 1] + a)
            if j < size - 1:
                down = d[j + 1]
                v = min(v, down[i] + a)
                if i < size - 1:
                    v = min(v, down[i + 1] + b)
                if i:
                    v = min(v, down[i - 1] + b)
            row[i] = v
    field = np.clip(np.array(d) * cell, 0, 255).astype("u1")
    print("water map cell", round(cell, 1), "solid", int(solid.sum()), "y", y, "radius", radius)
    return {"x0": x0, "z0": z0, "span": span, "size": size, "y": y, "cx": cx, "cz": cz, "radius": radius, "field": b64(field)}


WATER_MAP = water_map()


# ---------------------------------------------------------------- Scattered grass and mushrooms, shared with Scripts/ue/build_foliage.py
def scatter():
    """UE axes: x, y, ground height, yaw, size. Fixed seed, so the sample and the level always match."""
    rng = random.Random(20261105)
    grass, mushrooms = [], []

    def good_cells(region):
        o, h = region["owner"], region["height"]
        cells = []
        for j in range(1, region["h"] - 1):
            for i in range(1, region["w"] - 1):
                if o[j, i] and o[j, i + 1] and o[j, i - 1] and o[j + 1, i] and o[j - 1, i]:
                    if max(abs(h[j, i + 1] - h[j, i - 1]), abs(h[j + 1, i] - h[j - 1, i])) < 20:
                        cells.append((j, i))
        return cells

    def place(region, j, i, out, spread, size):
        x = region["x0"] + (i + .5) * region["cell"] + rng.uniform(-spread, spread)
        z = region["z0"] + (j + .5) * region["cell"] + rng.uniform(-spread, spread)
        out.append([round(x, 1), round(z, 1), round(float(region["height"][j, i]), 1), rng.randrange(360), round(rng.uniform(*size), 2)])

    for region, grass_count, mushroom_groups in zip(GROUND, (170, 130, 50), (7, 6, 2)):
        cells = good_cells(region)
        rng.shuffle(cells)
        taken = []

        def apart(j, i, gap):
            return all((j - a) ** 2 + (i - b) ** 2 >= gap ** 2 for a, b in taken)

        count = 0
        for j, i in cells:
            if count >= mushroom_groups:
                break
            if apart(j, i, 30):
                taken.append((j, i))
                count += 1
                for _ in range(rng.choice((2, 3))):
                    place(region, j, i, mushrooms, 45, (0.8, 1.2))
        count = 0
        for j, i in cells:
            if count >= grass_count:
                break
            if apart(j, i, 4):
                taken.append((j, i))
                count += 1
                place(region, j, i, grass, 8, (0.8, 1.5))
    return grass, mushrooms


SCATTER_GRASS, SCATTER_MUSHROOMS = scatter()


def blade_list(total=50000):
    """Grass blades for the areas the artist set to 草浪, at the sample's middle quality: x, y, height, yaw, width, tallness in UE axes."""
    rng = np.random.default_rng(20261105)
    open_area = sum(int((g["owner"] > 0).sum()) * g["cell"] ** 2 for g in GROUND)
    out_lists = {}
    for region in GROUND:
        if region["name"] == "wind":
            continue
        for number, part in enumerate(region["parts"], 1):
            cells = np.argwhere(region["owner"] == number)
            count = int(round(total * len(cells) * region["cell"] ** 2 / open_area))
            pick = cells[rng.integers(0, len(cells), count)]
            x = region["x0"] + (pick[:, 1] + rng.random(count)) * region["cell"]
            y = region["z0"] + (pick[:, 0] + rng.random(count)) * region["cell"]
            z = region["height"][pick[:, 0], pick[:, 1]] - 1
            out_lists[part] = np.c_[x, y, z, rng.random(count) * 360, 5 + rng.random(count) * 5, 0.7 + rng.random(count) * 0.7].astype("<f4")
    return out_lists


BLADES = blade_list()
with open(os.path.join(out, "..", "..", "ue", "data", "ground_blades.json"), "w", encoding="utf-8") as fh:
    json.dump({k: b64(v) for k, v in BLADES.items()}, fh)
print("blades", {k: len(v) for k, v in BLADES.items()})
share = os.path.join(out, "..", "..", "ue", "data", "ground_scatter.json")
with open(share, "w", encoding="utf-8") as fh:
    json.dump({"grass": SCATTER_GRASS, "mushroom": SCATTER_MUSHROOMS}, fh, separators=(",", ":"))
print("scatter grass", len(SCATTER_GRASS), "mushrooms", len(SCATTER_MUSHROOMS))
GRASS_SPOTS = [(-300, -4700, 451, 462, 0), (-560, -4740, 451, 462, 70), (-430, -4910, 451, 462, 150), (-250, -4850, 451, 462, 230)]
MUSHROOM_SPOTS = [(-420, -4750, 451, 497, 20), (-360, -4820, 451, 497, 140), (-500, -4830, 451, 497, 260)]
all_grass = GRASS_SPOTS + [(x, y, z, z + 11 * k, yaw) for x, y, z, yaw, k in SCATTER_GRASS]
all_mushrooms = MUSHROOM_SPOTS + [(x, y, z, z + 46 * k, yaw) for x, y, z, yaw, k in SCATTER_MUSHROOMS]
# Boxes read back from the merged level: two plants at the water court's landing; the first mushrooms and grass of each list are the wood court's own.
courts += [
    build("plant_round", "plant_round", ((r".*", "plantRound"),), np.eye(4), fits=fit_to_level("plant_round", [(3933, 258, 150, 256, 0)])),
    build("plant_pine", "plant_pine", ((r".*", "plantPine"),), np.eye(4), fits=fit_to_level("plant_pine", [(3734, -42, 150, 248, 0)])),
    build("mushroom", "prop_mushroom", ((r".*", "propMushroom"),), np.eye(4), fits=fit_to_level("prop_mushroom", all_mushrooms), base_count=len(MUSHROOM_SPOTS)),
    build("grass", "prop_grass", ((r".*", "propGrass"),), np.eye(4), fits=fit_to_level("prop_grass", all_grass), base_count=len(GRASS_SPOTS)),
]
result = {
    "courts": courts,
    "prims": prims,
    "veg": veg,
    "ground": [{"name": g["name"], "parts": g["parts"], "x0": g["x0"], "z0": g["z0"], "cell": g["cell"], "w": g["w"], "h": g["h"],
                "height": b64(g["height"]), "owner": b64(g["owner"])} for g in GROUND],
    "water": WATER_MAP,
}
# Working data for Scripts/ue/art_partition.py; regenerated, so it stays out of the repository.
port_dir = os.path.join(out, "..", "..", "..", "Saved", "EchoArt")
os.makedirs(port_dir, exist_ok=True)
import pickle
with open(os.path.join(port_dir, "sample_parts.pkl"), "wb") as fh:
    pickle.dump(PORT, fh, protocol=4)
sdf_bytes = base64.b64decode(WATER_MAP["field"])
import struct as _struct
import zlib
rows = b"".join(b"\0" + sdf_bytes[i * WATER_MAP["size"]:(i + 1) * WATER_MAP["size"]] for i in range(WATER_MAP["size"]))


def png_chunk(tag, data):
    return _struct.pack(">I", len(data)) + tag + data + _struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff)


with open(os.path.join(port_dir, "T_EchoWaterDistance.png"), "wb") as fh:
    fh.write(b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", _struct.pack(">IIBBBBB", WATER_MAP["size"], WATER_MAP["size"], 8, 0, 0, 0, 0)) + png_chunk(b"IDAT", zlib.compress(rows, 9)) + png_chunk(b"IEND", b""))
with open(os.path.join(out, "..", "..", "ue", "data", "water_map.json"), "w", encoding="utf-8") as fh:
    json.dump({k: WATER_MAP[k] for k in ("x0", "z0", "span", "y")}, fh)
with open(f"{out}/garden.json", "w", encoding="utf-8") as fh:
    json.dump(result, fh, separators=(",", ":"), ensure_ascii=False)
parts = {}
for court in result["courts"]:
    for m in court["meshes"]:
        parts[m["part"]] = parts.get(m["part"], 0) + m["idx"] // 3 * len(m["instances"])
print("parts", len(parts), "total tris", sum(parts.values()))
print(sorted(parts.items()))
