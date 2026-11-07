"""Art port, step 2 of 4: decides which colour part each face of each level model belongs to.

Faces are matched by level position to the sample's parts, so UE gets exactly the split the artist tuned.
Geometry is not touched. Writes Saved/EchoArt/partition.json and Scripts/ue/data/art_parts.json.
Run with plain Python after Scripts/three/build_garden_data.py and art_dump.py: python art_partition.py
"""
import base64
import json
import os
import pickle
import re

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SAVED = os.path.join(HERE, '..', '..', 'Saved', 'EchoArt')
THREE = os.path.join(HERE, '..', 'three')


def rotate(q, v):
    u = np.array(q[:3])
    return v + 2 * np.cross(u, np.cross(u, v) + q[3] * v)


def nearest(query, points, chunk=400):
    """Index and distance of the closest point, in chunks so large models fit in memory."""
    index = np.zeros(len(query), int)
    distance = np.zeros(len(query))
    for start in range(0, len(query), chunk):
        part = query[start:start + chunk]
        d = ((part[:, None, :] - points[None, :, :]) ** 2).sum(2)
        index[start:start + chunk] = d.argmin(1)
        distance[start:start + chunk] = np.sqrt(d.min(1))
    return index, distance


def facing(points, triangles, weight=200.0):
    """Face direction scaled to centimetres, ignoring winding, which differs between the tools."""
    a, b, c = points[triangles[:, 0]], points[triangles[:, 1]], points[triangles[:, 2]]
    n = np.cross(b - a, c - a)
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    major = np.abs(n).argmax(1)
    n *= np.sign(n[np.arange(len(n)), major])[:, None]
    return n * weight


with open(os.path.join(SAVED, 'sample_parts.pkl'), 'rb') as fh:
    sample = pickle.load(fh)
meshes = json.load(open(os.path.join(SAVED, 'ue_meshes.json'), encoding='utf-8'))
raw = open(os.path.join(SAVED, 'ue_meshes.bin'), 'rb').read()
result, off, worst, unmatched = [], 0, [], []
for mesh in meshes:
    nv, nt = mesh['verts'], mesh['tris']
    P = np.frombuffer(raw, '<f4', nv * 3, off).reshape(-1, 3).astype(float)
    off += nv * 12
    T = np.frombuffer(raw, '<i4', nt * 3, off).reshape(-1, 3)
    off += nt * 12
    key = mesh['keys'][0]
    entries = None
    if key == 'tower/*':
        entries = next(v for k, v in sample.items() if k.startswith('tower/'))
    else:
        entries = sample.get(key)
    if entries is None:
        unmatched.append(key)
        continue
    # Sample coordinates are UE (x, z, y).
    world = rotate(mesh['q'], P * np.array(mesh['s'])) + np.array(mesh['t'])
    world = world[:, [0, 2, 1]]
    # Low-poly faces are triangulated differently in the two tools, so direction counts as well as position.
    centres = np.c_[world[T].mean(1), facing(world, T)]
    parts = [e[0] for e in entries]
    all_centres = np.concatenate([np.c_[e[1][e[2]].mean(1), facing(e[1].astype(float), e[2])] for e in entries])
    owner = np.concatenate([np.full(len(e[2]), i) for i, e in enumerate(entries)])
    index, distance = nearest(centres, all_centres)
    face_part = owner[index]
    used = sorted(set(face_part.tolist()))
    slot_of = {p: i for i, p in enumerate(used)}
    # A vertex takes its gradient from the part of the first face using it.
    vertex_part = np.full(nv, -1)
    for tri, p in zip(T, face_part):
        vertex_part[tri[vertex_part[tri] < 0]] = p
    grad = np.zeros(nv, 'u1')
    for p in used:
        which = np.nonzero(vertex_part == p)[0]
        if len(which):
            found, _ = nearest(world[which], entries[p][1].astype(float))
            grad[which] = entries[p][3][found]
    if len(used) > 1:
        worst.append((float(np.percentile(distance, 99)), key))
    result.append({'path': mesh['path'], 'parts': [parts[p] for p in used], 'slots': base64.b64encode(np.array([slot_of[p] for p in face_part.tolist()], 'u1').tobytes()).decode(),
                   'grad': base64.b64encode(grad.tobytes()).decode(), 'tris': nt, 'verts': nv, 'gaps': mesh['gaps']})
with open(os.path.join(SAVED, 'partition.json'), 'w', encoding='utf-8') as fh:
    json.dump(result, fh)
worst.sort(reverse=True)
print('matched', len(result), 'unmatched', unmatched[:20])
print('models split into several parts:', len(worst), 'largest 99th-percentile distance (cm):', [(round(a, 2), b) for a, b in worst[:8]])

# ---------------------------------------------------------------- The artist's values, by the sample's part keys
html = open(os.path.join(THREE, 'style_sample.html'), encoding='utf-8').read()
names = {}
for key, name in re.findall(r"^\s*(\w+): part\('([^']+)'", html, re.M):
    names[name] = (key, '风铃院')
area = None
for line in html.splitlines():
    found = re.match(r"addParts\('([^']+)'", line.strip())
    if found:
        area = found.group(1)
    found = re.match(r"\s*\['(\w+)', '([^']+)', (?:\[\[|null)", line)
    if found and area:
        names[found.group(2)] = (found.group(1), area)
art = json.load(open(os.path.join(THREE, 'data', 'art_params.json'), encoding='utf-8'))
parts = {}
for name, values in art['部件'].items():
    key, where = names[name]
    parts[key] = {'name': name, 'area': where, 'restored': values['复苏渐变'], 'silent': values['沉寂渐变'], 'rough': values['粗糙度'], 'metal': values['金属度'],
                  'emit': values['自发光'], 'clay': values['起伏厘米'], 'clayScale': values['起伏尺度'], 'grain': values['颗粒'], 'rim': values['边缘光']}
output = {'parts': parts, 'palette': art['调色盘'], 'sliders': art['拉条'], 'ground': art.get('地面效果'), 'water': art.get('水效果')}
with open(os.path.join(HERE, 'data', 'art_parts.json'), 'w', encoding='utf-8') as fh:
    json.dump(output, fh, ensure_ascii=False, indent=1)
used_parts = sorted({p for m in result for p in m['parts']})
print('parts in models', len(used_parts), 'art parts', len(parts), 'missing art', [p for p in used_parts if p not in parts])
