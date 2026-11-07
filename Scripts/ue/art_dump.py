# Art port, step 1 of 4: writes every model used by the merged level to Saved/EchoArt, in level coordinates. Changes nothing.
# Run: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/art_dump.py -EnablePlugins=GeometryScripting -unattended -nop4 -nosplash
import json
import os
import struct
import unreal

OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'EchoArt')
os.makedirs(OUT, exist_ok=True)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
GS = unreal.GeometryScript_AssetUtils
Q = unreal.GeometryScript_MeshQueries
L = unreal.GeometryScript_List
TREE = 'FBXASC230FBXASC160FBXASC145'


def log(s):
    unreal.log('TWR ' + s)


def sample_key(folder, label):
    """The sample data's name for a level actor's model."""
    for court, name in (('FengLingYuan', 'wind'), ('LuoYeYuan', 'wood'), ('JingShuiYuan', 'water')):
        prefix = court + '_'
        if folder == court and label.startswith(prefix):
            return name + '/' + label[len(prefix):].replace('树', TREE)
    return None


les.load_level('/Game/LEVEL/HuiXiangYuan')
wanted = {}


def add(mesh, key, transform):
    path = mesh.get_path_name()
    if path.startswith('/Engine/'):
        return
    item = wanted.setdefault(path, {'path': path, 'keys': [], 'mesh': mesh, 'transform': transform})
    item['keys'].append(key)


for a in eas.get_all_level_actors():
    cls = a.get_class().get_name()
    label = a.get_actor_label()
    folder = str(a.get_folder_path())
    if cls == 'StaticMeshActor':
        comp = a.static_mesh_component
        if not comp.static_mesh:
            continue
        key = sample_key(folder, label)
        if label == '蘑菇':
            key = 'mushroom/mushroom#0'
        elif label == '草':
            key = 'grass/grass#0'
        if key:
            add(comp.static_mesh, key, comp.get_world_transform())
    elif cls == 'PlantActor':
        comp = [x for x in a.get_components_by_class(unreal.StaticMeshComponent) if x.get_name() == 'Mesh'][0]
        name = 'plant_round' if label == '圆树' else 'plant_pine'
        add(comp.static_mesh, '%s/%s#0' % (name, name), comp.get_world_transform())
    elif cls == 'EchoBellTower':
        comp = [x for x in a.get_components_by_class(unreal.StaticMeshComponent) if x.get_name() == 'TowerMesh'][0]
        add(comp.static_mesh, 'tower/*', comp.get_world_transform())

index = []
with open(os.path.join(OUT, 'ue_meshes.bin'), 'wb') as fh:
    for item in wanted.values():
        dm = unreal.DynamicMesh()
        options = unreal.GeometryScriptCopyMeshFromAssetOptions()
        lod = unreal.GeometryScriptMeshReadLOD()
        dm, outcome = GS.copy_mesh_from_static_mesh_v2(item['mesh'], dm, options, lod, True)
        _, positions, gaps_v = Q.get_all_vertex_positions(dm, False)
        _, triangles, gaps_t = Q.get_all_triangle_indices(dm, False)
        verts = L.convert_vector_list_to_array(positions)
        tris = L.convert_triangle_list_to_array(triangles)
        fh.write(struct.pack('<%df' % (len(verts) * 3), *[c for v in verts for c in (v.x, v.y, v.z)]))
        fh.write(struct.pack('<%di' % (len(tris) * 3), *[c for t in tris for c in (t.x, t.y, t.z)]))
        t = item['transform']
        index.append({'path': item['path'], 'keys': item['keys'], 'verts': len(verts), 'tris': len(tris), 'gaps': bool(gaps_v or gaps_t),
                      't': [t.translation.x, t.translation.y, t.translation.z], 'q': [t.rotation.x, t.rotation.y, t.rotation.z, t.rotation.w],
                      's': [t.scale3d.x, t.scale3d.y, t.scale3d.z]})
with open(os.path.join(OUT, 'ue_meshes.json'), 'w', encoding='utf-8') as fh:
    json.dump(index, fh, ensure_ascii=False)
log('dumped %d meshes, %d triangles' % (len(index), sum(x['tris'] for x in index)))
