# Art port, step 3 of 4: builds the materials from the artist's values in data/art_parts.json.
# Replaces everything in /Game/LEVEL/Echo/Art, including values art tuned there.
# Run with ECHO_REBUILD=1: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/art_materials.py -unattended -nop4 -nosplash
import json
import os
import unreal

if os.environ.get('ECHO_REBUILD') != '1':
    unreal.log_error('TWR refused: this replaces the art materials. Set ECHO_REBUILD=1 to run it on purpose.')
    raise SystemExit(1)

EAL = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
ml = unreal.MaterialEditingLibrary
FOLDER = '/Game/LEVEL/Echo/Art'
HERE = os.path.dirname(os.path.abspath(__file__))
SAVED = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'EchoArt')
ART = json.load(open(os.path.join(HERE, 'data', 'art_parts.json'), encoding='utf-8'))
WATER = json.load(open(os.path.join(HERE, 'data', 'water_map.json'), encoding='utf-8'))
SLIDERS = ART['sliders']


def log(s):
    unreal.log('TWR ' + s)


def linear(hex_colour):
    """A display colour from the sample as a linear colour."""
    def channel(text):
        c = int(text, 16) / 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    h = hex_colour.lstrip('#')
    return unreal.LinearColor(channel(h[:2]), channel(h[2:4]), channel(h[4:6]), 1)


NOISE = '''struct EN {
  float H(float3 p){ p = frac(p * .1031); p += dot(p, p.zyx + 31.32); return frac((p.x + p.y) * p.z); }
  float N(float3 p){ float3 i = floor(p), f = frac(p); f = f * f * (3. - 2. * f);
    return lerp(lerp(lerp(H(i), H(i + float3(1,0,0)), f.x), lerp(H(i + float3(0,1,0)), H(i + float3(1,1,0)), f.x), f.y),
                lerp(lerp(H(i + float3(0,0,1)), H(i + float3(1,0,1)), f.x), lerp(H(i + float3(0,1,1)), H(i + float3(1,1,1)), f.x), f.y), f.z); }
  float Clay(float3 p){ return N(p) * .68 + N(p * 2.7 + 7.) * .32; }
};
EN e;
'''
# Colours fade from silent to restored with the court's own value; the mask says which court a material belongs to.
COLOUR = NOISE + '''
float restore = dot(RMask, float3(RW, RD, RA)) + RMaskW;
float patch = e.Clay(WP / Patch) - .5;
float t = saturate(.5 + (Grad - .5) * GradK + patch * .3);
float3 base = lerp(lerp(A1, A2, t), lerp(B1, B2, t), restore);
base *= 1. + (e.N(WP / GrainScale) - .5) * Grain * .5;
if (FlowerK > .5) {
  base *= lerp(.84, 1.08, e.Clay(float3(WP.xy / 95., 2.)));
  float2 q = WP.xy / 38.;
  float2 id = floor(q), f = frac(q) - .5;
  float2 c = float2(e.H(float3(id, 5.)), e.H(float3(id, 7.))) - .5;
  float pick = e.H(float3(id, 3.));
  float patches = smoothstep(.42, .6, e.Clay(float3(WP.xy / 300., 1.)));
  float size = .1 + .16 * e.H(float3(id, 9.));
  float dot1 = smoothstep(size, size * .65, length(f - c * .55)) * step(.35, e.H(float3(id, 11.))) * patches;
  float3 petal = pick < .34 ? FA : (pick < .67 ? FB : FC);
  base = lerp(base, petal, dot1 * restore);
}
return base;
'''
NORMAL = NOISE + '''
float3 q = WP / ClayScale; float d = .22;
float h0 = e.Clay(q);
float3 g = float3(e.Clay(q + float3(d,0,0)) - h0, e.Clay(q + float3(0,d,0)) - h0, e.Clay(q + float3(0,0,d)) - h0) / (d * ClayScale) * Clay;
if (Grain > 0.) {
  float3 p = WP / GrainScale; float d2 = .35; float n0 = e.N(p);
  g += float3(e.N(p + float3(d2,0,0)) - n0, e.N(p + float3(0,d2,0)) - n0, e.N(p + float3(0,0,d2)) - n0) / (d2 * GrainScale) * Grain;
}
return normalize(N - (g - dot(g, N) * N));
'''
WATER_CODE = NOISE + '''
float restore = dot(RMask, float3(RW, RD, RA)) + RMaskW;
float2 uv = (WP.xy - RectOrigin.xy) / RectSpan;
float sd = Texture2DSample(Sdf, SdfSampler, uv).r * 255.;
float wob = (e.Clay(float3(WP.xy / 70., Time * .12)) - .5) * 26.;
float3 deep = lerp(A1, B1, restore), shallow = lerp(A2, B2, restore);
float steps = floor(saturate((sd + wob) / 210.) * 3. + .5) / 3.;
float3 water = lerp(shallow, deep, steps);
float lines = smoothstep(.93, .985, sin((sd + wob) * .05 - Time)) * smoothstep(190., 40., sd);
float collar = smoothstep(15., 7., sd + wob * .4);
float foam = max(collar, lines * .55) * (.35 + .65 * restore);
foam += smoothstep(.62, .78, e.Clay(float3(WP.xy / 150., Time * .08))) * .07 * (.35 + .65 * restore);
return float4(lerp(water, Foam, saturate(foam)), saturate(foam));
'''
BEND = '''
float2 p = WP.xy;
float gust = sin(dot(p, float2(.011, .017)) + Time * 1.4) + .5 * sin(dot(p, float2(-.023, .013)) + Time * 2.3);
float2 off = float2(.85, .53) * (gust * .6 + .5) * Wind.x * H * H * 21.;
float2 to = p - Player.xy;
float d = length(to);
float k = smoothstep(Wind.y, Wind.y * .2, d);
if (d > 1.) off += to / d * k * H * 39.;
float restore = dot(RMask, float3(RW, RD, RA)) + RMaskW;
return float3(off.x, off.y, -k * H * 9. - (1. - (.35 + .65 * restore)) * H * Wind.z * 2.2);
'''
# 落叶院 ground pattern, the same as PATTERN in Scripts/three/style_sample.html. WoodPattern is centre x, y, radius
# and start angle; the game writes it and the progress into MPC_EchoArt. PatternK switches it on per material instance.
PATTERN_CODE = '''
float2 d = (WP.xy - PC.xy) / max(PC.z, 1.);
float r = length(d);
if (r > 1.02 || K < .5) return float3(0, 0, 0);
float a = fmod(atan2(d.y, d.x) - PC.w + 12.566371, 6.2831853);
float k = floor(a / .7853982);
float la = a - (k + .5) * .7853982;
float t = saturate((r - .22) / .64);
float halfW = .33 * pow(max(sin(t * 3.14159), 0.), .8);
float inLobe = step(.22, r) * step(r, .86);
float w = .010 + .004 * t;
// "line" is a reserved word in HLSL.
float stroke = smoothstep(w, w * .3, abs(abs(la) - halfW) * r) * inLobe;
stroke = max(stroke, smoothstep(.006, .002, abs(la) * r) * step(.26, r) * step(r, .8));
float ring = smoothstep(.012, .004, abs(r - .2)) + smoothstep(.01, .003, abs(r - .95));
float lit = step(k + .5, P * 8.);
float full = step(.999, P);
return Col * (stroke * lerp(.12, 1., lit) + ring * lerp(.12, 1., full)) * 1.8 * H;
'''
SKY = '''
float3 d = normalize(WP - Cam);
float e0 = d.z; float a = atan2(d.x, d.y);
struct SN { float h(float x){ return frac(sin(x * 127.1) * 43758.5453); } float n(float x){ float i = floor(x), f = frac(x); f = f * f * (3. - 2. * f); return lerp(h(i), h(i + 1.), f); } };
SN s;
float3 col = lerp(Low, Mid, smoothstep(0., .16, e0));
col = lerp(col, Top, smoothstep(.12, .55, e0));
float far = .052 + .05 * s.n(a * 3.1 + 2.) + .016 * s.n(a * 11.);
float near = .012 + .042 * s.n(a * 4.7 + 9.) + .012 * s.n(a * 17.);
col = lerp(col, lerp(Far, Low, .28), smoothstep(far + .003, far - .003, e0));
col = lerp(col, Near, smoothstep(near + .003, near - .003, e0));
float3 mist = Mist * (.93 + .1 * s.n(a * 2.3 + e0 * 14.) + .05 * s.n(a * 7. - e0 * 31.));
col = lerp(col, mist, smoothstep(.022, -.02, e0));
return col;
'''
# Runs before tonemapping and does the sample's whole final pass: painted bands of light, fog, ink lines, wobble, paper and its grade.
# The three-argument lookup returns pre-exposed colour, and the engine scales the result again, so both ends divide by PreExposure.
# With manual exposure the tonemapper then shows exactly what this returns.
POST = '''
struct PN { float h(float2 p){ return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
  float n(float2 p){ float2 i = floor(p), f = frac(p); f = f * f * (3. - 2. * f);
    return lerp(lerp(h(i), h(i + float2(1,0)), f.x), lerp(h(i + float2(0,1)), h(i + float2(1,1)), f.x), f.y); } };
PN e;
float2 uv0 = GetSceneTextureUV(Parameters);
float2 size = View.ViewSizeAndInvSize.xy;
float2 uv = uv0 + (float2(e.n(uv0 * 90.), e.n(uv0 * 90. + 17.)) - .5) * Wobble * .0042;
float3 c = SceneTextureLookup(uv, 14, false).rgb / View.PreExposure;
float3 base = SceneTextureLookup(uv, 5, false).rgb;
float depth = SceneTextureLookup(uv, 1, false).r;
float3 luma = float3(.2126, .7152, .0722);
float baseL = dot(base, luma);
float rough = SceneTextureLookup(uv, 11, false).r;
if (baseL > .002 && depth < 1e6) {
  // Dense blades darken each other in the engine's contact shading, which the sample's grass does not suffer from. Roughness 1 means grass.
  float y = dot(c, luma) / baseL * LightGain * (rough > .97 ? GrassLight : 1.);
  if (rough < .06) {
    // Water is the only surface this smooth. The sample keeps its pigment and only lets the light brighten or dim it.
    // Light beyond what the sun and sky can give comes from effects drawn over the water, and stays on top.
    float over = max(y - 2.2, 0.);
    float x = min(saturate(min(y, 2.2) * CelGain), .999) * Cel; float fl = floor(x);
    float q = (fl + smoothstep(.5 - CelSoft, .5 + CelSoft, x - fl)) / Cel;
    float3 dark = lerp(float3(1, 1, 1), Tint, ShadowMix);
    float lit = dot(lerp(dark, float3(1, 1, 1), q) * lerp(.62, 1.12, q), luma);
    c = base * (.58 + .48 * min(lit, 1.5)) + (over > 0. ? c - base * 2.2 / LightGain : float3(0, 0, 0));
  } else if (y < 2.2) {
    float x = min(saturate(y * CelGain), .999) * Cel; float fl = floor(x);
    float q = (fl + smoothstep(.5 - CelSoft, .5 + CelSoft, x - fl)) / Cel;
    float3 dark = lerp(float3(1, 1, 1), Tint, ShadowMix);
    c = base * lerp(dark, float3(1, 1, 1), q) * lerp(.62, 1.12, q);
  }
}
// Everything but the sky fades into the fog. The sample pushes the fog back when the camera pulls away; here a high camera does the same.
if (depth < 3e5) { float q = depth / max(FogDistance, Cam.z * 3.3); c = lerp(c, FogColor, 1. - exp(-q * q * Fog)); }
float2 lineStep = LineWidth / size;
float dx = SceneTextureLookup(uv + float2(lineStep.x, 0), 1, false).r + SceneTextureLookup(uv - float2(lineStep.x, 0), 1, false).r - 2. * depth;
float dy = SceneTextureLookup(uv + float2(0, lineStep.y), 1, false).r + SceneTextureLookup(uv - float2(0, lineStep.y), 1, false).r - 2. * depth;
float edge = smoothstep(.004, .016, (abs(dx) + abs(dy)) / max(depth, 1.));
// Grass is the only surface with roughness 1. Ink lines would turn its blades into black hatching, as they would in the sample.
edge *= step(rough, .97);
if (depth < 1e5) c = lerp(c, c * Ink, saturate(edge * Outline));
float2 pix = uv * size;
float grain = e.n(pix / 2.3) * .6 + e.n(pix / 7.) * .4;
float wash = e.n(uv * 9.) * .5 + e.n(uv * 23.) * .5;
c = lerp(c, c * (.8 + .42 * grain) * (.88 + .24 * wash) + .05, Paper);
c = max(c * Expo, 0.);
// The sample's tone curve, display encoding and final soft contrast. The engine encodes for display itself, so the result goes back to linear.
float low = min(c.r, min(c.g, c.b));
c -= low < .08 ? low - 6.25 * low * low : .04;
float peak = max(c.r, max(c.g, c.b));
if (peak >= .76) {
  float knee = 1. - .76;
  float np = 1. - knee * knee / (peak + knee - .76);
  c *= np / peak;
  c = lerp(c, float3(np, np, np), 1. - 1. / (.15 * (peak - np) + 1.));
}
c = max(c, 0.);
float3 o = lerp(c * 12.92, 1.055 * pow(max(c, 1e-5), 1. / 2.4) - .055, step(.0031308, c));
o = saturate(lerp(o, o * o * (3. - 2. * o), .32));
return lerp(o / 12.92, pow((o + .055) / 1.055, 2.4), step(.04045, o)) / View.PreExposure;
'''


def fresh(name, cls, factory):
    """An empty asset. An existing one is reused, so anything already pointing at it stays connected."""
    path = FOLDER + '/' + name
    if EAL.does_asset_exist(path):
        asset = unreal.load_asset(path)
        if isinstance(asset, unreal.Material):
            ml.delete_all_material_expressions(asset)
        return asset
    return at.create_asset(name, FOLDER, cls, factory)


def vec(m, name, default=(0, 0, 0, 1), x=-1400, y=0):
    e = ml.create_material_expression(m, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', unreal.LinearColor(*default))
    return e


def num(m, name, default=0.0, x=-1400, y=0):
    e = ml.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property('parameter_name', name)
    e.set_editor_property('default_value', default)
    return e


def custom(m, code, inputs, output=unreal.CustomMaterialOutputType.CMOT_FLOAT3, x=-500, y=0):
    """inputs maps a name in the code to the node feeding it, or (node, output name)."""
    e = ml.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    e.set_editor_property('code', code)
    e.set_editor_property('output_type', output)
    items = []
    for name in inputs:
        item = unreal.CustomInput()
        item.set_editor_property('input_name', name)
        items.append(item)
    e.set_editor_property('inputs', items)
    for name, source in inputs.items():
        node, pin = source if isinstance(source, tuple) else (source, '')
        ml.connect_material_expressions(node, pin, e, name)
    return e


def collection_value(m, name, x=-1700, y=0):
    e = ml.create_material_expression(m, unreal.MaterialExpressionCollectionParameter, x, y)
    e.set_editor_property('collection', COLLECTION)
    e.set_editor_property('parameter_name', name)
    return e


def restore_inputs(m):
    mask = vec(m, 'RestoreMask', (0, 0, 0, 1))
    return {'RMask': mask, 'RMaskW': (mask, 'A'), 'RW': collection_value(m, 'RestoreWind'), 'RD': collection_value(m, 'RestoreWood'), 'RA': collection_value(m, 'RestoreWater')}


def gradient_inputs(m):
    return {'A1': vec(m, 'SilentA'), 'A2': vec(m, 'SilentB'), 'B1': vec(m, 'RestoredA'), 'B2': vec(m, 'RestoredB')}


def pattern_node(m, height_node=None):
    """The ground pattern's light; height_node fades it towards the foot of a grass blade."""
    world = ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1400, 1300)
    if height_node is None:
        height_node = ml.create_material_expression(m, unreal.MaterialExpressionConstant, -1400, 1500)
        height_node.set_editor_property('r', 1.0)
    return custom(m, PATTERN_CODE, {'WP': world, 'PC': collection_value(m, 'WoodPattern', y=1400), 'P': collection_value(m, 'WoodPatternProgress', y=1500),
                                    'K': num(m, 'PatternK', 0.0, y=1600), 'Col': vec(m, 'PatternColor', tuple(getattr(linear('#ffd36b'), c) for c in 'rgb') + (1,), y=1700), 'H': height_node}, y=1300)


def wire_glow(m, base_node):
    """Machine states glow through EmissiveColor and EmissiveStrength, which the game sets; SelfGlow is the part's own light.
    EmissiveMinZ also switches a part off for good: the props' stone parts set it out of reach so only their symbols glow."""
    world = ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1400, 900)
    code = custom(m, 'return E * S * saturate((WP.z - MinZ) / max(Soft, 1.)) + B * Self + Pat;', {
        'E': vec(m, 'EmissiveColor', (0, 0, 0, 1)), 'S': num(m, 'EmissiveStrength', 0.0), 'WP': world, 'MinZ': num(m, 'EmissiveMinZ', -1e6),
        'Soft': num(m, 'EmissiveSoft', 1.0), 'B': base_node, 'Self': num(m, 'SelfGlow', 0.0), 'Pat': pattern_node(m)}, y=600)
    ml.connect_material_property(code, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def finish(m, usages=('MATUSAGE_INSTANCED_STATIC_MESHES', 'MATUSAGE_NANITE')):
    for usage in usages:
        ml.set_material_usage(m, getattr(unreal.MaterialUsage, usage))
    ml.recompile_material(m)
    EAL.save_loaded_asset(m)


# ---------------------------------------------------------------- Shared values
COLLECTION = fresh('MPC_EchoArt', unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
scalars = []
for name, value in (('RestoreWind', 1.0), ('RestoreWood', 1.0), ('RestoreWater', 1.0), ('WoodPatternProgress', 0.0)):
    item = unreal.CollectionScalarParameter()
    item.set_editor_property('parameter_name', name)
    item.set_editor_property('default_value', value)
    scalars.append(item)
COLLECTION.set_editor_property('scalar_parameters', scalars)
vectors = []
for name, value in (('PlayerPosition', (0, 0, -1e5, 1)), ('Wind', (SLIDERS['windK'], SLIDERS['pushR'], SLIDERS['grassH'], 1)), ('WoodPattern', (0, 0, 1, 0))):
    item = unreal.CollectionVectorParameter()
    item.set_editor_property('parameter_name', name)
    item.set_editor_property('default_value', unreal.LinearColor(*value))
    vectors.append(item)
COLLECTION.set_editor_property('vector_parameters', vectors)
EAL.save_loaded_asset(COLLECTION)

# ---------------------------------------------------------------- Water distance map
# AssetImportTask would try to open the content browser, which does not exist in a commandlet.
importer = unreal.InterchangeManager.get_interchange_manager_scripted()
parameters = unreal.ImportAssetParameters()
parameters.is_automated = True
parameters.replace_existing = True
importer.import_asset(FOLDER, unreal.InterchangeManager.create_source_data(os.path.join(SAVED, 'T_EchoWaterDistance.png')), parameters)
if hasattr(importer, 'wait_until_all_tasks_done'):
    importer.wait_until_all_tasks_done(False)
distance = unreal.load_asset(FOLDER + '/T_EchoWaterDistance')
distance.set_editor_property('srgb', False)
distance.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE)
distance.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
distance.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
distance.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
EAL.save_loaded_asset(distance)

# ---------------------------------------------------------------- Master surface
m = fresh('M_EchoArt', unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('two_sided', True)
m.set_editor_property('tangent_space_normal', False)
world = ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1700, -600)
vertex = ml.create_material_expression(m, unreal.MaterialExpressionVertexColor, -1700, -400)
inputs = {'WP': world, 'Grad': (vertex, 'R'), 'GradK': num(m, 'GradK', SLIDERS['gradK']), 'Patch': num(m, 'PatchSize', 300.0), 'GrainScale': num(m, 'GrainScale', 3.0), 'Grain': num(m, 'Grain', 0.0),
          'FlowerK': num(m, 'FlowerK', 0.0), 'FA': vec(m, 'FlowerA'), 'FB': vec(m, 'FlowerB'), 'FC': vec(m, 'FlowerC')}
inputs.update(gradient_inputs(m))
inputs.update(restore_inputs(m))
base = custom(m, COLOUR, inputs, y=-300)
ml.connect_material_property(base, '', unreal.MaterialProperty.MP_BASE_COLOR)
ml.connect_material_property(num(m, 'Roughness', 0.78), '', unreal.MaterialProperty.MP_ROUGHNESS)
ml.connect_material_property(num(m, 'Metallic', 0.0), '', unreal.MaterialProperty.MP_METALLIC)
normal = custom(m, NORMAL, {'WP': world, 'N': ml.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -1000, 200), 'ClayScale': num(m, 'ClayScale', 40.0), 'Clay': num(m, 'ClayAmount', 0.0),
                            'GrainScale': inputs['GrainScale'], 'Grain': inputs['Grain']}, y=200)
ml.connect_material_property(normal, '', unreal.MaterialProperty.MP_NORMAL)
wire_glow(m, base)
finish(m)
MASTER = m

# ---------------------------------------------------------------- Water
m = fresh('M_EchoArtWater', unreal.Material, unreal.MaterialFactoryNew())
world = ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1700, -600)
tex = ml.create_material_expression(m, unreal.MaterialExpressionTextureObject, -1700, -300)
tex.set_editor_property('texture', distance)
tex.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE)
time = ml.create_material_expression(m, unreal.MaterialExpressionTime, -1700, -200)
inputs = {'WP': world, 'Sdf': tex, 'Time': time, 'RectOrigin': vec(m, 'DistanceOrigin', (WATER['x0'], WATER['z0'], 0, 1)), 'RectSpan': num(m, 'DistanceSpan', WATER['span']), 'Foam': vec(m, 'FoamColor', (1, 1, 1, 1))}
inputs.update(gradient_inputs(m))
inputs.update(restore_inputs(m))
water = custom(m, WATER_CODE, inputs, unreal.CustomMaterialOutputType.CMOT_FLOAT4, y=-300)
mask = ml.create_material_expression(m, unreal.MaterialExpressionComponentMask, -200, -300)
for pin, on in (('r', True), ('g', True), ('b', True), ('a', False)):
    mask.set_editor_property(pin, on)
ml.connect_material_expressions(water, '', mask, '')
ml.connect_material_property(mask, '', unreal.MaterialProperty.MP_BASE_COLOR)
ml.connect_material_property(num(m, 'Roughness', 0.05), '', unreal.MaterialProperty.MP_ROUGHNESS)
# Painted flat as in the sample: a sky reflection would push the water out of the painted bands.
ml.connect_material_property(num(m, 'Specular', 0.0), '', unreal.MaterialProperty.MP_SPECULAR)
wire_glow(m, mask)
finish(m)
WATER_MASTER = m

# ---------------------------------------------------------------- Grass blades
m = fresh('M_EchoArtBlade', unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('two_sided', True)
m.set_editor_property('tangent_space_normal', False)
world = ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1700, -600)
world.set_editor_property('world_position_shader_offset', unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
vertex = ml.create_material_expression(m, unreal.MaterialExpressionVertexColor, -1700, -400)
time = ml.create_material_expression(m, unreal.MaterialExpressionTime, -1700, -200)
inputs = {'WP': world, 'Grad': (vertex, 'R'), 'GradK': num(m, 'GradK', SLIDERS['gradK']), 'Patch': num(m, 'PatchSize', 300.0), 'GrainScale': num(m, 'GrainScale', 3.0), 'Grain': num(m, 'Grain', 0.0),
          'FlowerK': num(m, 'FlowerK', 0.0), 'FA': vec(m, 'FlowerA'), 'FB': vec(m, 'FlowerB'), 'FC': vec(m, 'FlowerC')}
inputs.update(gradient_inputs(m))
restore = restore_inputs(m)
inputs.update(restore)
base = custom(m, COLOUR + '', inputs, y=-300)
tip = custom(m, 'return B * lerp(.72, 1.12, H);', {'B': base, 'H': (vertex, 'R')}, y=-100)
ml.connect_material_property(tip, '', unreal.MaterialProperty.MP_BASE_COLOR)
ml.connect_material_property(num(m, 'Roughness', 1.0), '', unreal.MaterialProperty.MP_ROUGHNESS)
up = ml.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, 200)
up.set_editor_property('constant', unreal.LinearColor(0, 0, 1, 1))
ml.connect_material_property(up, '', unreal.MaterialProperty.MP_NORMAL)
bend = {'WP': world, 'H': (vertex, 'R'), 'Time': time, 'Wind': collection_value(m, 'Wind'), 'Player': collection_value(m, 'PlayerPosition')}
bend.update(restore)
ml.connect_material_property(custom(m, BEND, bend, y=400), '', unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
blade_height = custom(m, 'return .4 + .6 * H;', {'H': (vertex, 'R')}, output=unreal.CustomMaterialOutputType.CMOT_FLOAT1, y=1200)
ml.connect_material_property(pattern_node(m, blade_height), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
finish(m)
BLADE_MASTER = m


# ---------------------------------------------------------------- One instance per part
def set_part(mi, key, part, ground=False):
    area_mask = {'风铃院': (1, 0, 0, 0), '落叶院': (0, 1, 0, 0), '镜水院': (0, 0, 1, 0)}.get(part['area'], (0, 0, 0, 1))
    ml.set_material_instance_vector_parameter_value(mi, 'RestoreMask', unreal.LinearColor(*area_mask))
    for name, source in (('RestoredA', part['restored'][0]), ('RestoredB', part['restored'][1]), ('SilentA', part['silent'][0]), ('SilentB', part['silent'][1])):
        ml.set_material_instance_vector_parameter_value(mi, name, linear(source))
    # 0.05 marks water for the watercolour pass, so no other part goes that smooth.
    for name, value in (('Roughness', 0.05 if key == 'water' else max(part['rough'], 0.1)), ('Metallic', part['metal']), ('SelfGlow', part['emit']), ('PatchSize', max(part['clayScale'] * 5, 60.0)),
                        ('ClayScale', max(part['clayScale'], 1.0)), ('ClayAmount', part['clay'] * SLIDERS['clay']), ('GrainScale', 3.0), ('Grain', part['grain'] * SLIDERS['grain'])):
        ml.set_material_instance_scalar_parameter_value(mi, name, value)


PALETTE = ART['palette']
made = 0
for key, part in ART['parts'].items():
    parent = WATER_MASTER if key == 'water' else MASTER
    mi = fresh('MI_Art_' + key, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    ml.set_material_instance_parent(mi, parent)
    set_part(mi, key, part)
    if key == 'water':
        ml.set_material_instance_vector_parameter_value(mi, 'FoamColor', linear(PALETTE['light']))
    ground_mode = (ART.get('ground') or {})
    if (key == 'ground' and ground_mode.get('wind') == '花甸') or (key in ('woodLawn', 'woodMound') and ground_mode.get('wood') == '花甸') or (key == 'hubTop' and ground_mode.get('hub') == '花甸'):
        ml.set_material_instance_scalar_parameter_value(mi, 'FlowerK', 1.0)
        for name, role in (('FlowerA', 'warm'), ('FlowerB', 'sun'), ('FlowerC', 'light')):
            ml.set_material_instance_vector_parameter_value(mi, name, linear(PALETTE[role]))
    EAL.save_loaded_asset(mi)
    made += 1
for key in ('woodLawn', 'woodMound', 'hubTop'):
    mi = fresh('MI_Art_blade_' + key, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    ml.set_material_instance_parent(mi, BLADE_MASTER)
    set_part(mi, key, ART['parts'][key])
    if key == 'woodLawn':
        ml.set_material_instance_scalar_parameter_value(mi, 'PatternK', 1.0)
    EAL.save_loaded_asset(mi)
# The ground pattern lights on the wood court's lawn and the blades growing on it.
ml.set_material_instance_scalar_parameter_value(unreal.load_asset(FOLDER + '/MI_Art_woodLawn'), 'PatternK', 1.0)
EAL.save_loaded_asset(unreal.load_asset(FOLDER + '/MI_Art_woodLawn'))
log('part materials %d' % made)

# ---------------------------------------------------------------- Sky and the watercolour pass
m = fresh('M_EchoArtSky', unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('two_sided', True)
# Marked as sky so the sky light can capture it for the garden's ambient light.
m.set_editor_property('is_sky', True)
sky_top, sky_mid, sky_low = PALETTE['sky']


def mix(a, b, t):
    return tuple(getattr(linear(a), c) * (1 - t) + getattr(linear(b), c) * t for c in 'rgb') + (1,)


inputs = {'WP': ml.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1700, -600), 'Cam': ml.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS, -1700, -400),
          'Top': vec(m, 'SkyTop', (linear(sky_top).r, linear(sky_top).g, linear(sky_top).b, 1)), 'Mid': vec(m, 'SkyMid', (linear(sky_mid).r, linear(sky_mid).g, linear(sky_mid).b, 1)),
          'Low': vec(m, 'SkyLow', (linear(sky_low).r, linear(sky_low).g, linear(sky_low).b, 1)), 'Far': vec(m, 'HillFar', mix(PALETTE['deep2'], sky_low, 0.55)),
          'Near': vec(m, 'HillNear', mix(PALETTE['deep2'], sky_low, 0.28)), 'Mist': vec(m, 'SkyMist', mix(sky_low, '#ffffff', 0.35))}
ml.connect_material_property(custom(m, SKY, inputs), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
finish(m, ())

# The water curtain: a pale see-through column, as in the sample.
m = fresh('M_EchoArtCurtain', unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
m.set_editor_property('two_sided', True)
curtain_part = ART['parts']['curtain']['restored'][1]
ml.connect_material_property(vec(m, 'CurtainColor', tuple(getattr(linear(curtain_part), c) for c in 'rgb') + (1,)), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
ml.connect_material_property(num(m, 'Opacity', 0.35), '', unreal.MaterialProperty.MP_OPACITY)
finish(m, ())

# The mist sea: its two colours in big soft patches, as bright as the sample's top painted band plus its own glow, melting into the sky's mist band.
mist = unreal.load_asset('/Game/LEVEL/Echo/Materials/M_EchoMist')
ml.delete_all_material_expressions(mist)
mist_code = NOISE + '''
float3 c = lerp(Dark, Light, saturate(.5 + (e.Clay(WP / Patch) - .5) * PatchK)) * Bright;
return lerp(c, Far, smoothstep(FadeNear, FadeFar, length(WP - Cam)));
'''
mist_inputs = {'WP': ml.create_material_expression(mist, unreal.MaterialExpressionWorldPosition, -1700, -600), 'Cam': ml.create_material_expression(mist, unreal.MaterialExpressionCameraPositionWS, -1700, -500),
               'Bright': num(mist, 'Brightness', 1.82), 'Patch': num(mist, 'PatchSize', 2600.0), 'PatchK': num(mist, 'PatchAmount', 1.6), 'Dark': vec(mist, 'MistDark', (0.56, 0.66, 0.74, 1)), 'Light': vec(mist, 'MistLight', (0.97, 0.98, 0.98, 1)),
               'Far': vec(mist, 'MistFar', mix(sky_low, '#ffffff', 0.35)), 'FadeNear': num(mist, 'FadeNear', 9000.0), 'FadeFar': num(mist, 'FadeFar', 40000.0)}
ml.connect_material_property(custom(mist, mist_code, mist_inputs), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
ml.recompile_material(mist)
EAL.save_loaded_asset(mist)

m = fresh('M_EchoArtPost', unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_BLOOM if hasattr(unreal.BlendableLocation, 'BL_SCENE_COLOR_BEFORE_BLOOM') else unreal.BlendableLocation.BL_BEFORE_TONEMAPPING)
scene = ml.create_material_expression(m, unreal.MaterialExpressionSceneTexture, -1700, -600)
scene.set_editor_property('scene_texture_id', unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
inputs = {'Unused': scene, 'Cam': ml.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS, -1700, -500), 'Wobble': num(m, 'Wobble', SLIDERS['wobble']), 'Outline': num(m, 'Outline', SLIDERS['outline']), 'Paper': num(m, 'Paper', SLIDERS['paper']), 'Expo': num(m, 'Exposure', SLIDERS['expo']),
          'Cel': num(m, 'CelSteps', 4.0), 'CelSoft': num(m, 'CelSoft', 0.32), 'CelGain': num(m, 'CelGain', 0.58), 'LightGain': num(m, 'LightGain', 1.6), 'GrassLight': num(m, 'GrassLight', 1.35), 'ShadowMix': num(m, 'ShadowMix', SLIDERS['shadowMix']), 'LineWidth': num(m, 'LineWidth', 1.2),
          'Fog': num(m, 'FogAmount', SLIDERS['fog']), 'FogDistance': num(m, 'FogDistance', 9000.0), 'FogColor': vec(m, 'FogColor', tuple(getattr(linear('#f4e4d0'), c) for c in 'rgb') + (1,)),
          'Tint': vec(m, 'ShadowTint', tuple(getattr(linear('#7f9ae8'), c) for c in 'rgb') + (1,)), 'Ink': vec(m, 'Ink', tuple(getattr(linear('#6a6a90'), c) for c in 'rgb') + (1,))}
ml.connect_material_property(custom(m, POST, inputs), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
finish(m, ())
# The flow beads and other effects draw this through instanced meshes; without the usage flag a packaged game shows the default material.
glow = unreal.load_asset('/Game/LEVEL/Tower1/Materials/M_TowerParticle')
ml.set_material_usage(glow, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
ml.recompile_material(glow)
EAL.save_loaded_asset(glow)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
log('materials saved: %d assets' % len(EAL.list_assets(FOLDER, recursive=False)))
