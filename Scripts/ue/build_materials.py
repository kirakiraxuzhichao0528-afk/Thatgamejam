# Rebuilds the materials the garden scripts and game code load by path.
# Replaces M_EchoSurface and the mist material, including any values art tuned on them.
# Run with ECHO_REBUILD=1: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/build_materials.py -unattended -nop4 -nosplash
import os
import unreal

# Art may have placed things by hand, so a plain run must never overwrite them.
if os.environ.get('ECHO_REBUILD') != '1':
    unreal.log_error('TWR refused: this script overwrites work done in the editor. Set ECHO_REBUILD=1 to run it on purpose.')
    raise SystemExit(1)

EAL = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
ml = unreal.MaterialEditingLibrary
FOLDER = '/Game/LEVEL/Echo/Materials'


def scalar(m, name, default, x, y):
    e = ml.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', default)
    return e


def vector(m, name, default, x, y):
    e = ml.create_material_expression(m, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', unreal.LinearColor(*default, 1))
    return e


# Opaque surface used by every puzzle part. Two-sided because some court meshes have reversed faces.
path = FOLDER + '/M_EchoSurface'
if EAL.does_asset_exist(path):
    EAL.delete_asset(path)
m = at.create_asset('M_EchoSurface', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('two_sided', True)
base = vector(m, 'BaseColor', (0.55, 0.55, 0.55), -900, -300)
rough = scalar(m, 'Roughness', 0.8, -900, -100)
color = vector(m, 'EmissiveColor', (0, 0, 0), -900, 100)
strength = scalar(m, 'EmissiveStrength', 0.0, -900, 300)
min_z = scalar(m, 'EmissiveMinZ', -1000000.0, -1200, 500)
soft = scalar(m, 'EmissiveSoft', 1.0, -1200, 650)
world = ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1500, 400)
height = ml.create_material_expression(m, unreal.MaterialExpressionComponentMask, -1300, 400)
height.set_editor_property('r', False)
height.set_editor_property('g', False)
height.set_editor_property('b', True)
height.set_editor_property('a', False)
ml.connect_material_expressions(world, '', height, '')
above = ml.create_material_expression(m, unreal.MaterialExpressionSubtract, -1000, 450)
ml.connect_material_expressions(height, '', above, 'A')
ml.connect_material_expressions(min_z, '', above, 'B')
ratio = ml.create_material_expression(m, unreal.MaterialExpressionDivide, -800, 500)
ml.connect_material_expressions(above, '', ratio, 'A')
ml.connect_material_expressions(soft, '', ratio, 'B')
mask = ml.create_material_expression(m, unreal.MaterialExpressionSaturate, -650, 500)
ml.connect_material_expressions(ratio, '', mask, '')
glow = ml.create_material_expression(m, unreal.MaterialExpressionMultiply, -550, 200)
ml.connect_material_expressions(color, '', glow, 'A')
ml.connect_material_expressions(strength, '', glow, 'B')
masked = ml.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, 300)
ml.connect_material_expressions(glow, '', masked, 'A')
ml.connect_material_expressions(mask, '', masked, 'B')
ml.connect_material_property(base, '', unreal.MaterialProperty.MP_BASE_COLOR)
ml.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
ml.connect_material_property(masked, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
for usage in ('MATUSAGE_NANITE', 'MATUSAGE_INSTANCED_STATIC_MESHES'):
    ml.set_material_usage(m, getattr(unreal.MaterialUsage, usage))
ml.recompile_material(m)

# Mist sea of the merged garden: two layers of slow noise drifting past each other. MI_EchoMist holds the values art can tune.
for name in ('MI_EchoMist', 'M_EchoMist'):
    path = FOLDER + '/' + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
m = at.create_asset('M_EchoMist', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)


def drifting_noise(flow_name, flow, scale_name, scale, y):
    """Noise in 0..1 that drifts over the world with time."""
    world_pos = ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1500, y)
    time = ml.create_material_expression(m, unreal.MaterialExpressionTime, -1700, y + 120)
    speed = vector(m, flow_name, flow, -1700, y + 220)
    moved = ml.create_material_expression(m, unreal.MaterialExpressionMultiply, -1450, y + 150)
    ml.connect_material_expressions(time, '', moved, 'A')
    ml.connect_material_expressions(speed, '', moved, 'B')
    shifted = ml.create_material_expression(m, unreal.MaterialExpressionAdd, -1250, y + 60)
    ml.connect_material_expressions(world_pos, '', shifted, 'A')
    ml.connect_material_expressions(moved, '', shifted, 'B')
    size = scalar(m, scale_name, scale, -1250, y + 220)
    scaled = ml.create_material_expression(m, unreal.MaterialExpressionMultiply, -1050, y + 100)
    ml.connect_material_expressions(shifted, '', scaled, 'A')
    ml.connect_material_expressions(size, '', scaled, 'B')
    noise = ml.create_material_expression(m, unreal.MaterialExpressionNoise, -850, y + 100)
    noise.set_editor_property('scale', 1.0)
    noise.set_editor_property('levels', 3)
    noise.set_editor_property('output_min', 0.0)
    noise.set_editor_property('output_max', 1.0)
    ml.connect_material_expressions(scaled, '', noise, 'Position')
    return noise


first = drifting_noise('FlowA', (26.0, 11.0, 0.0), 'ScaleA', 0.0011, -500)
second = drifting_noise('FlowB', (-15.0, 19.0, 0.0), 'ScaleB', 0.0027, 0)
blend = ml.create_material_expression(m, unreal.MaterialExpressionMultiply, -600, -200)
ml.connect_material_expressions(first, '', blend, 'A')
ml.connect_material_expressions(second, '', blend, 'B')
deep = vector(m, 'MistDark', (0.56, 0.66, 0.74), -600, -500)
light = vector(m, 'MistLight', (0.97, 0.98, 0.98), -600, -350)
mix = ml.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -300, -350)
ml.connect_material_expressions(deep, '', mix, 'A')
ml.connect_material_expressions(light, '', mix, 'B')
ml.connect_material_expressions(blend, '', mix, 'Alpha')
ml.connect_material_property(mix, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
ml.recompile_material(m)
mist = at.create_asset('MI_EchoMist', FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
ml.set_material_instance_parent(mist, m)

unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
for x in EAL.list_assets(FOLDER):
    unreal.log('TWR material asset ' + x)
