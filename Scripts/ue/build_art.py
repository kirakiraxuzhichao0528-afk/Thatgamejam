# Creates DA_EchoArt, the single art entry point, listing what each look uses now.
# It never touches an existing asset, so it is safe to run at any time.
# Run: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/build_art.py -unattended -nop4 -nosplash
import unreal

EAL = unreal.EditorAssetLibrary
FOLDER = '/Game/LEVEL/Echo'
PATH = FOLDER + '/DA_EchoArt'
SPHERE = unreal.load_asset('/Engine/BasicShapes/Sphere')
CYLINDER = unreal.load_asset('/Engine/BasicShapes/Cylinder')


def log(s):
    unreal.log('TWR ' + s)


if EAL.does_asset_exist(PATH):
    log('DA_EchoArt already exists, left as it is')
else:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    les.load_level('/Game/LEVEL/JingShuiYuan')
    # The floats wear the shape of a lotus leaf from the water court model.
    lotus = [a for a in eas.get_all_level_actors() if a.get_actor_label() == 'Circle_027'][0].static_mesh_component.static_mesh

    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.EchoArtSettings.static_class())
    art = unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_EchoArt', FOLDER, unreal.EchoArtSettings, factory)
    meshes = {
        'tower': unreal.load_asset(FOLDER + '/Meshes/SM_BellTower'), 'tower_ring': unreal.load_asset(FOLDER + '/Meshes/SM_EchoRing'),
        'slot_wind': CYLINDER, 'slot_wood': CYLINDER, 'slot_water': CYLINDER,
        'pillar': CYLINDER, 'water_curtain': CYLINDER, 'lotus_float': lotus,
        'echo_orb': SPHERE, 'echo_ripple': CYLINDER, 'carried_orb': SPHERE, 'tutorial_marker': SPHERE,
        'flow_bead': SPHERE, 'guide_bead': SPHERE, 'listen_ring': unreal.load_asset(FOLDER + '/Meshes/SM_EchoRing'),
    }
    for name, mesh in meshes.items():
        part = art.get_editor_property(name)
        part.set_editor_property('mesh', mesh)
        art.set_editor_property(name, part)
    EAL.save_loaded_asset(art)
    log('DA_EchoArt created with %d parts, lotus %s' % (len(meshes), lotus.get_name()))
