"""Dumps model geometry and every instance's matrix from FBX or OBJ, without changing anything.
Run with Maya's Python: mayapy dump_models.py <output folder> <name>=<model file> [<name>=<model file> ...]
"""
import json
import os
import struct
import sys

import maya.standalone

maya.standalone.initialize(name="python")
import maya.api.OpenMaya as om
import maya.cmds as cmds

cmds.loadPlugin("fbxmaya", quiet=True)
cmds.loadPlugin("objExport", quiet=True)
out_dir = sys.argv[1]


def clean(text):
    return text.replace("FBXASC046", "_").replace("FBXASC040", "_").replace("FBXASC041", "")


for item in sys.argv[2:]:
    name, path = item.split("=", 1)
    cmds.file(new=True, force=True)
    if path.lower().endswith(".obj"):
        cmds.file(path, i=True, type="OBJ", ignoreVersion=True, options="mo=0")
    else:
        cmds.file(path, i=True, type="FBX", ignoreVersion=True, options="v=0")
    meta = {"meshes": []}
    with open(os.path.join(out_dir, name + ".raw"), "wb") as fh:
        for shape in cmds.ls(type="mesh", noIntermediate=True, long=True) or []:
            selection = om.MSelectionList()
            selection.add(shape)
            dag = selection.getDagPath(0)
            instances = []
            for path_to in om.MDagPath.getAllPathsTo(dag.node()):
                parent = om.MDagPath(path_to)
                parent.pop()
                instances.append({"label": clean(parent.fullPathName().split("|")[-1]), "m": list(path_to.inclusiveMatrix())})
            mesh = om.MFnMesh(dag)
            points = mesh.getPoints(om.MSpace.kObject)
            normals = mesh.getNormals(om.MSpace.kObject)
            _, vertex_list = mesh.getVertices()
            _, normal_ids = mesh.getNormalIds()
            tri_counts, tri_verts = mesh.getTriangleOffsets()
            remap, P, N, I = {}, [], [], []
            for corner in tri_verts:
                key = (vertex_list[corner], normal_ids[corner])
                index = remap.get(key)
                if index is None:
                    index = remap[key] = len(P)
                    a, b = points[key[0]], normals[key[1]]
                    P.append((a.x, a.y, a.z))
                    N.append((b.x, b.y, b.z))
                I.append(index)
            fh.write(struct.pack("<%df" % (len(P) * 3), *[c for v in P for c in v]))
            fh.write(struct.pack("<%df" % (len(N) * 3), *[c for v in N for c in v]))
            fh.write(struct.pack("<%dI" % len(I), *I))
            meta["meshes"].append({"name": clean(mesh.name()), "verts": len(P), "idx": len(I), "instances": instances})
    with open(os.path.join(out_dir, name + ".json"), "w") as fh:
        json.dump(meta, fh)
    print(name, "meshes", len(meta["meshes"]), "tris", sum(m["idx"] for m in meta["meshes"]) // 3)
    sys.stdout.flush()
os._exit(0)
