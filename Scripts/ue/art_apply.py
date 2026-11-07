# Art port, step 4 of 4: gives the models their material slots and gradients, then sets up the level's look.
# Vertices do not move: each model only gains material slots and a vertex colour holding its 0..1 gradient.
# This overwrites material changes on these models and the level's lights, so it needs ECHO_REBUILD=1.
# Run: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/art_apply.py -EnablePlugins=GeometryScripting -unattended -nop4 -nosplash
import base64
import json
import math
import os
import unreal

if os.environ.get('ECHO_REBUILD') != '1':
    unreal.log_error('TWR refused: this overwrites the models\' materials and the level\'s lights. Set ECHO_REBUILD=1 to run it on purpose.')
    raise SystemExit(1)

EAL = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
GS = unreal.GeometryScript_AssetUtils
Q = unreal.GeometryScript_MeshQueries
L = unreal.GeometryScript_List
MAT = unreal.GeometryScript_Materials
VC = unreal.GeometryScript_VertexColors
EDIT = unreal.GeometryScript_MeshEdits
NEW = unreal.GeometryScript_NewAssetUtils
FOLDER = '/Game/LEVEL/Echo/Art'
MESHES = FOLDER + '/Meshes'
HERE = os.path.dirname(os.path.abspath(__file__))
SAVED = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'EchoArt')
ART = json.load(open(os.path.join(HERE, 'data', 'art_parts.json'), encoding='utf-8'))
SLIDERS = ART['sliders']
PALETTE = ART['palette']


def log(s):
    unreal.log('TWR ' + s)


def linear(hex_colour):
    def channel(text):
        c = int(text, 16) / 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    h = hex_colour.lstrip('#')
    return unreal.LinearColor(channel(h[:2]), channel(h[2:4]), channel(h[4:6]), 1)


def material(key):
    return unreal.load_asset('%s/MI_Art_%s' % (FOLDER, key))


def read_mesh(mesh):
    dm = unreal.DynamicMesh()
    dm, _ = GS.copy_mesh_from_static_mesh_v2(mesh, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD(), True)
    return dm


def write_mesh(dm, mesh, parts, recompute=False):
    options = unreal.GeometryScriptCopyMeshToAssetOptions()
    options.set_editor_property('replace_materials', True)
    options.set_editor_property('new_materials', [material(p) if isinstance(p, str) else p for p in parts])
    options.set_editor_property('new_material_slot_names', [p if isinstance(p, str) else p.get_name() for p in parts])
    if recompute:
        options.set_editor_property('enable_recompute_normals', True)
        options.set_editor_property('enable_recompute_tangents', True)
    GS.copy_mesh_to_static_mesh(dm, mesh, options, unreal.GeometryScriptMeshWriteLOD(), True)


def set_slots_and_gradient(dm, slots, grad):
    MAT.enable_material_i_ds(dm)
    MAT.set_all_triangle_material_i_ds(dm, L.convert_array_to_index_list(slots))
    VC.set_mesh_per_vertex_colors(dm, L.convert_array_to_color_list([unreal.LinearColor(g, g, g, 1) for g in grad]))


# ---------------------------------------------------------------- Models from the level
partition = json.load(open(os.path.join(SAVED, 'partition.json'), encoding='utf-8'))
done, skipped, moved = 0, [], 0
for item in partition:
    mesh = unreal.load_asset(item['path'].split('.')[0])
    dm = read_mesh(mesh)
    if Q.get_vertex_count(dm) != item['verts'] or Q.get_num_triangle_i_ds(dm) != item['tris']:
        skipped.append(item['path'])
        continue
    before = mesh.get_bounding_box()
    slots = list(base64.b64decode(item['slots']))
    grad = [g / 255 for g in base64.b64decode(item['grad'])]
    set_slots_and_gradient(dm, slots, grad)
    write_mesh(dm, mesh, item['parts'])
    after = mesh.get_bounding_box()
    if max(abs(before.min.x - after.min.x), abs(before.max.z - after.max.z), abs(before.max.x - after.max.x)) > 0.01:
        moved += 1
    EAL.save_loaded_asset(mesh)
    done += 1
log('models with slots %d, skipped %s, bounds changed %d' % (done, skipped[:6], moved))


# ---------------------------------------------------------------- Plain shapes with gradients, and the added plants
def create_mesh(name, dm, parts, recompute=False):
    path = MESHES + '/' + name
    if EAL.does_asset_exist(path):
        mesh = unreal.load_asset(path)
    else:
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.set_editor_property('enable_recompute_normals', recompute)
        options.set_editor_property('enable_recompute_tangents', recompute)
        mesh, _ = NEW.create_new_static_mesh_asset_from_mesh(dm, path, options)
    write_mesh(dm, mesh, parts, recompute)
    body = mesh.get_editor_property('body_setup')
    if body:
        body.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    EAL.save_loaded_asset(mesh)
    return mesh


def positions(dm):
    _, listed, _ = Q.get_all_vertex_positions(dm, False)
    return L.convert_vector_list_to_array(listed)


def triangles(dm):
    _, listed, _ = Q.get_all_triangle_indices(dm, False)
    return L.convert_triangle_list_to_array(listed)


def shape(engine_path, name, part, axis):
    dm = read_mesh(unreal.load_asset(engine_path))
    verts = positions(dm)
    values = [getattr(v, axis) for v in verts]
    low, high = min(values), max(values)
    grad = [(x - low) / max(high - low, 1e-6) for x in values]
    set_slots_and_gradient(dm, [0] * Q.get_num_triangle_i_ds(dm), grad)
    return create_mesh(name, dm, [part])


ROAD = shape('/Engine/BasicShapes/Cube', 'SM_ArtRoad', 'road', 'x')
BOX = shape('/Engine/BasicShapes/Cube', 'SM_ArtBox', 'arch', 'z')
NODE = shape('/Engine/BasicShapes/Cylinder', 'SM_ArtCylinder', 'roadNode', 'z')

# The terrace is one cylinder with a lawn on top: two slots, the top's gradient running outward.
dm = read_mesh(unreal.load_asset('/Engine/BasicShapes/Cylinder'))
verts, tris = positions(dm), triangles(dm)
top = max(v.z for v in verts)
radius = max(math.hypot(v.x, v.y) for v in verts)
low = min(v.z for v in verts)
grad = [math.hypot(v.x, v.y) / radius if v.z > top - 0.01 else (v.z - low) / (top - low) for v in verts]
slots = [1 if all(verts[i].z > top - 0.01 for i in (t.x, t.y, t.z)) else 0 for t in tris]
set_slots_and_gradient(dm, slots, grad)
HUB = create_mesh('SM_ArtTerrace', dm, ['hubSide', 'hubTop'])


def build_from_lists(points, faces, grad):
    dm = unreal.DynamicMesh()
    dm, _ = EDIT.add_vertices_to_mesh(dm, L.convert_array_to_vector_list([unreal.Vector(*p) for p in points]))
    dm, _ = EDIT.add_triangles_to_mesh(dm, L.convert_array_to_triangle_list([unreal.IntVector(*f) for f in faces]))
    VC.set_mesh_per_vertex_colors(dm, L.convert_array_to_color_list([unreal.LinearColor(g, g, g, 1) for g in grad]))
    return dm


# A leaf one unit tall, tapering upward; foliage scale sets its real size.
leaf_points, leaf_faces = [], []
for i in range(5):
    y = i / 4
    w = (1 - y * y) * 0.5
    leaf_points += [(-w, 0, y), (w, 0, y)]
for i in range(4):
    a = i * 2
    leaf_faces += [(a, a + 1, a + 2), (a + 1, a + 3, a + 2)]
create_mesh('SM_ArtBlade', build_from_lists(leaf_points, leaf_faces, [p[2] for p in leaf_points]), ['woodLawn'], True)


def ico(radius_value, stretch, seed, offset=(0, 0, 0)):
    """The sample's soft blob: a rounded ball with a little low-frequency swelling."""
    t = (1 + 5 ** 0.5) / 2
    points = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    faces = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    for _ in range(2):
        cache, next_faces = {}, []

        def middle(a, b):
            key = (min(a, b), max(a, b))
            if key not in cache:
                cache[key] = len(points)
                points.append(tuple((points[a][k] + points[b][k]) / 2 for k in range(3)))
            return cache[key]

        for a, b, c in faces:
            ab, bc, ca = middle(a, b), middle(b, c), middle(c, a)
            next_faces += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        faces = next_faces
    out = []
    for x, y, z in points:
        size = math.sqrt(x * x + y * y + z * z)
        x, y, z = x / size * radius_value, y / size * radius_value, z / size * radius_value
        k = 1 + 0.07 * math.sin(x * 0.09 + seed) * math.sin(y * 0.11 + seed * 2) * math.sin(z * 0.08 + seed * 3)
        out.append((x * k + offset[0], y * k + offset[1], z * k * stretch + offset[2]))
    return out, faces


def merged(blobs):
    points, faces = [], []
    for blob_points, blob_faces in blobs:
        base_index = len(points)
        points += blob_points
        faces += [(a + base_index, b + base_index, c + base_index) for a, b, c in blob_faces]
    low_z, high_z = min(p[2] for p in points), max(p[2] for p in points)
    return points, faces, [(p[2] - low_z) / max(high_z - low_z, 1e-6) for p in points]


def capsule(r, length, centre_z):
    rings, sides, points, faces = 16, 18, [], []
    for j in range(rings + 1):
        angle = -math.pi / 2 + j / rings * math.pi
        z = math.sin(angle) * r + (length / 2 if j >= rings / 2 else -length / 2) + centre_z
        ring = math.cos(angle) * r
        for i in range(sides):
            a = i / sides * 2 * math.pi
            points.append((math.cos(a) * ring, math.sin(a) * ring, z))
    for j in range(rings):
        for i in range(sides):
            a, b, c, d = j * sides + i, j * sides + (i + 1) % sides, (j + 1) * sides + i, (j + 1) * sides + (i + 1) % sides
            faces += [(a, c, b), (b, c, d)]
    low_z, high_z = min(p[2] for p in points), max(p[2] for p in points)
    return points, faces, [(p[2] - low_z) / (high_z - low_z) for p in points]


create_mesh('SM_ArtVegPill', build_from_lists(*capsule(46, 165, 125)), ['vegPill'], True)
create_mesh('SM_ArtVegBush', build_from_lists(*merged([ico(58, .82, 1, (0, 0, 42)), ico(40, .8, 2, (46, 22, 28)), ico(34, .85, 3, (-44, -18, 24)), ico(26, .8, 4, (8, 30, 62))])), ['vegBush'], True)
create_mesh('SM_ArtVegSmall', build_from_lists(*merged([ico(17, 1.5, 5, (0, 0, 18)), ico(11, 1.1, 7, (17, 6, 14)), ico(9, 1.2, 9, (-14, -7, 13))])), ['vegSmall'], True)
log('shape meshes built')

# ---------------------------------------------------------------- The art entry point
art = unreal.load_asset('/Game/LEVEL/Echo/DA_EchoArt')


def set_part(name, key=None, mesh=None):
    part = art.get_editor_property(name)
    if key:
        part.set_editor_property('material', material(key))
    if mesh:
        part.set_editor_property('mesh', mesh)
    art.set_editor_property(name, part)


set_part('slot_wind', 'slotWind', NODE)
set_part('slot_wood', 'slotWood', NODE)
set_part('slot_water', 'slotWater', NODE)
set_part('pillar', 'pillar', NODE)
set_part('tutorial_marker', 'tutorial')
# The echoes glow in their voice's colour through the part's glow parameters.
set_part('echo_orb', 'ringBase')
set_part('carried_orb', 'ringBase')
art.set_editor_property('ring_materials', [material(k) for k in ('ringBase', 'ringWind', 'ringWood', 'ringWater')])
curtain = art.get_editor_property('water_curtain')
curtain.set_editor_property('material', unreal.load_asset(FOLDER + '/M_EchoArtCurtain'))
art.set_editor_property('water_curtain', curtain)
art.set_editor_property('drift_colors', [linear(PALETTE[k]) for k in ('warm', 'sun', 'sun', 'light')])
EAL.save_loaded_asset(art)

mist = unreal.load_asset('/Game/LEVEL/Echo/Materials/MI_EchoMist')
mist_part = ART['parts']['mist']
unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mist, 'MistDark', linear(mist_part['restored'][0]))
unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mist, 'MistLight', linear(mist_part['restored'][1]))
EAL.save_loaded_asset(mist)


# ---------------------------------------------------------------- Levels
def clear_overrides(comp):
    """The level copies its old material choices onto each actor; without them the model's own slots show."""
    for i in range(comp.get_num_materials()):
        comp.set_material(i, None)


for path in ('/Game/LEVEL/FengLingYuan', '/Game/LEVEL/LuoYeYuan', '/Game/LEVEL/JingShuiYuan'):
    les.load_level(path)
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == 'StaticMeshActor' and a.get_actor_label() not in ('Floor', 'SM_SkySphere') and a.static_mesh_component.static_mesh and not a.static_mesh_component.static_mesh.get_path_name().startswith('/Engine/'):
            clear_overrides(a.static_mesh_component)
    les.save_current_level()
    log('cleared old materials in ' + path)

les.load_level('/Game/LEVEL/HuiXiangYuan')
counts = {}


def dress(actor, mesh, key):
    comp = actor.static_mesh_component
    scale = actor.get_actor_scale3d()
    comp.set_static_mesh(mesh)
    clear_overrides(comp)
    if key:
        comp.set_material(0, material(key))
    counts[key or 'terrace'] = counts.get(key or 'terrace', 0) + 1


sky_actor, sun, sky_light, fog, volume = None, None, None, None, None
for a in eas.get_all_level_actors():
    label = a.get_actor_label()
    kind = a.get_class().get_name()
    if kind == 'StaticMeshActor':
        comp = a.static_mesh_component
        mesh = comp.static_mesh
        if label == 'SM_SkySphere':
            sky_actor = a
        elif label == 'Floor':
            # Far enough that its edge is lost in the mist band.
            _, extent = a.get_actor_bounds(False)
            if extent.x < 100000:
                scale = a.get_actor_scale3d()
                a.set_actor_scale3d(unreal.Vector(scale.x * 150000 / extent.x, scale.y * 150000 / extent.y, scale.z))
        elif not mesh:
            continue
        elif label == 'Hub_中央台地':
            dress(a, HUB, None)
        elif label == '雾桥':
            dress(a, ROAD, 'bridge')
        elif label.startswith('上台路'):
            dress(a, ROAD, 'rampRoad')
        elif '节点' in label:
            dress(a, NODE, 'roadNode')
        elif label.startswith(('主路', '入院路', '出院路', '回程路')):
            dress(a, ROAD, 'road')
        elif label == '雾桥拱门_顶':
            dress(a, BOX, 'archTop')
        elif label.startswith('雾桥拱门'):
            dress(a, BOX, 'arch')
        elif label == '镜水院桥头_占位':
            dress(a, NODE, 'landing')
        elif not mesh.get_path_name().startswith('/Engine/'):
            clear_overrides(comp)
    elif kind == 'PlantActor':
        for comp in a.get_components_by_class(unreal.StaticMeshComponent):
            if comp.get_name() == 'Mesh':
                clear_overrides(comp)
    elif kind == 'DirectionalLight':
        sun = a
    elif kind == 'SkyLight':
        sky_light = a
    elif kind == 'ExponentialHeightFog':
        fog = a
    elif kind == 'PostProcessVolume':
        volume = a
    elif kind in ('SkyAtmosphere', 'VolumetricCloud', 'EchoDriftActor'):
        eas.destroy_actor(a)
log('plain shapes dressed %s' % sorted(counts.items()))

# The sample's sky, with its painted hills, replaces the physical atmosphere.
if sky_actor:
    sky_actor.static_mesh_component.set_material(0, unreal.load_asset(FOLDER + '/M_EchoArtSky'))
    sky_actor.static_mesh_component.set_editor_property('cast_shadow', False)
    # The watercolour pass tells sky from ground by distance, so the sky stays well beyond the mist sea.
    _, extent = sky_actor.get_actor_bounds(False)
    if extent.x < 400000:
        scale = sky_actor.get_actor_scale3d()
        sky_actor.set_actor_scale3d(unreal.Vector(scale.x * 400000 / extent.x, scale.y * 400000 / extent.y, scale.z * 400000 / extent.z))

# Sun direction and strength from the artist's sliders.
if sun:
    el, az = SLIDERS['sunEl'], SLIDERS['sunAz']
    sun.set_actor_rotation(unreal.Rotator(0, -el, az + 180), False)
    component = sun.light_component
    component.set_intensity(SLIDERS['sun'])
    component.set_light_color(linear('#fff2dc'))
    component.set_atmosphere_sun_light(False)
if sky_light:
    component = sky_light.get_component_by_class(unreal.SkyLightComponent)
    component.set_intensity(SLIDERS['env'])
    component.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
    # Saved levels hold no capture from a commandlet, so the light captures the sky itself while running.
    component.set_real_time_capture(True)
if fog:
    component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    # The watercolour pass paints the fog, as the sample does.
    component.set_editor_property('fog_density', 0.0)

if not volume:
    volume = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    volume.set_actor_label('Art_水彩后处理')
    volume.set_folder_path('Lighting')
volume.set_editor_property('unbound', True)
settings = volume.get_editor_property('settings')
for field, value in (('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL), ('auto_exposure_bias', 0.0), ('auto_exposure_apply_physical_camera_exposure', False),
                     ('tone_curve_amount', 0.0), ('expand_gamut', 0.0), ('blue_correction', 0.0), ('vignette_intensity', 0.0), ('motion_blur_amount', 0.0),
                     ('bloom_intensity', SLIDERS['bloom']), ('ambient_occlusion_intensity', min(0.5 * SLIDERS['aoAmt'], 1.0)), ('ambient_occlusion_radius', 120.0),
                     ('dynamic_global_illumination_method', unreal.DynamicGlobalIlluminationMethod.NONE), ('reflection_method', unreal.ReflectionMethod.SCREEN_SPACE)):
    try:
        settings.set_editor_property(field, value)
        settings.set_editor_property('override_' + field, True)
    except Exception as error:
        log('post setting %s failed: %s' % (field, error))
blend = unreal.WeightedBlendable()
blend.set_editor_property('weight', 1.0)
blend.set_editor_property('object', unreal.load_asset(FOLDER + '/M_EchoArtPost'))
group = unreal.WeightedBlendables()
group.set_editor_property('array', [blend])
settings.set_editor_property('weighted_blendables', group)
volume.set_editor_property('settings', settings)

# Drifting effects over each area, in the sample's mid-quality amounts.
for kind, label, at, radius_value, count in ((unreal.EchoDrift.PETALS, '花瓣_风铃院', (-5805, 145, 720), 2100, 240), (unreal.EchoDrift.LEAVES, '落叶_落叶院', (0, -6000, 560), 1500, 240),
                                             (unreal.EchoDrift.FIREFLIES, '萤火_镜水院', (5333, -42, 165), 1500, 200), (unreal.EchoDrift.POLLEN, '花粉_中央台地', (0, 0, 820), 1250, 120)):
    drift = eas.spawn_actor_from_class(unreal.load_class(None, '/Script/that.EchoDriftActor'), unreal.Vector(*at), unreal.Rotator(0, 0, 0))
    drift.set_actor_label(label)
    drift.set_folder_path('Echo/Drift')
    drift.set_editor_property('kind', kind)
    drift.set_editor_property('radius', radius_value)
    drift.set_editor_property('count', count)

les.save_current_level()
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
log('level saved')
