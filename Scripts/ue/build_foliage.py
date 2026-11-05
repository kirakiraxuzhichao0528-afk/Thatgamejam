# Paints the ground grass and mushrooms into the merged level from data/ground_scatter.json, the same list the sample uses.
# It only touches these two foliage types and leaves the rest of the level alone, but it replaces any brushing done with them.
# Run with ECHO_REBUILD=1: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/build_foliage.py -unattended -nop4 -nosplash
import json
import os
import unreal

if os.environ.get('ECHO_REBUILD') != '1':
    unreal.log_error('TWR refused: this replaces foliage brushed in the editor. Set ECHO_REBUILD=1 to run it on purpose.')
    raise SystemExit(1)

EAL = unreal.EditorAssetLibrary
FOLDER = '/Game/LEVEL/Echo/Foliage'
HERE = os.path.dirname(os.path.abspath(__file__))
# Both meshes are placed at this scale in the level; the list holds variation on top of it.
BASE_SCALE = 10.0


def log(s):
    unreal.log('TWR ' + s)


def foliage_type(name, mesh_path):
    path = FOLDER + '/' + name
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.FoliageType_InstancedStaticMeshFactory() if hasattr(unreal, 'FoliageType_InstancedStaticMeshFactory') else None
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.FoliageType_InstancedStaticMesh, factory)
    asset.set_editor_property('mesh', unreal.load_asset(mesh_path))
    asset.set_editor_property('collision_with_world', False)
    EAL.save_loaded_asset(asset)
    return asset


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level('/Game/LEVEL/HuiXiangYuan')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
with open(os.path.join(HERE, 'data', 'ground_scatter.json'), encoding='utf-8') as fh:
    scatter = json.load(fh)
for key, name, mesh in (('grass', 'FT_Grass', '/Game/LEVEL/Echo/Meshes/SM_Grass'), ('mushroom', 'FT_Mushroom', '/Game/LEVEL/Echo/Meshes/SM_Mushroom')):
    kind = foliage_type(name, mesh)
    transforms = []
    for x, y, z, yaw, size in scatter[key]:
        s = BASE_SCALE * size
        transforms.append(unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw), unreal.Vector(s, s, s)))
    unreal.InstancedFoliageActor.remove_all_instances(world, kind)
    unreal.InstancedFoliageActor.add_instances(world, kind, transforms)
    log('%s placed %d' % (name, len(transforms)))
les.save_current_level()
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for a in actors:
    if a.get_class().get_name() == 'InstancedFoliageActor':
        total = sum(c.get_instance_count() for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent))
        log('foliage actor %s instances %d' % (a.get_name(), total))
log('foliage saved')
