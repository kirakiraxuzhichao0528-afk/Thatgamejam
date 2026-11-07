# Art port, after art_materials.py and art_apply.py: builds the props made in Scripts/three/props.js and puts them in the game.
# Reads Scripts/three/data/props/, which the style sample writes when opened as http://localhost:8765/?export.
# Gives the props' new parts their material instances, fills DA_EchoArt, and in HuiXiangYuan replaces the long bridge's
# walkway, its gate and the water court's landing, and adds the diverter's marks. Hand edits to these are overwritten,
# so it needs ECHO_REBUILD=1. It can run again: it finds what an earlier run placed.
# Run: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/art_props.py -EnablePlugins=GeometryScripting -unattended -nop4 -nosplash
import json
import math
import os
import unreal

if os.environ.get('ECHO_REBUILD') != '1':
    unreal.log_error('TWR refused: this replaces the props, DA_EchoArt entries and parts of the level. Set ECHO_REBUILD=1 to run it on purpose.')
    raise SystemExit(1)

EAL = unreal.EditorAssetLibrary
ml = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
GS = unreal.GeometryScript_AssetUtils
L = unreal.GeometryScript_List
MAT = unreal.GeometryScript_Materials
VC = unreal.GeometryScript_VertexColors
EDIT = unreal.GeometryScript_MeshEdits
NEW = unreal.GeometryScript_NewAssetUtils
# The subsystem is missing in a commandlet; the older library has the same section and collision calls.
SMES = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
FOLDER = '/Game/LEVEL/Echo/Art'
MESHES = FOLDER + '/Meshes'
HERE = os.path.dirname(os.path.abspath(__file__))
PROPS = os.path.join(HERE, '..', 'three', 'data', 'props')
ART = json.load(open(os.path.join(HERE, 'data', 'art_parts.json'), encoding='utf-8'))
SLIDERS = ART['sliders']
INFO = json.load(open(os.path.join(PROPS, 'parts.json'), encoding='utf-8'))
# Stone parts of machines stay dark when the machine glows; only their symbols, rings and crystals light up.
NEVER_GLOW = {'slotStone', 'pillarStone', 'tutorialStone'}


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


# ---------------------------------------------------------------- Material instances for the new parts
master = unreal.load_asset(FOLDER + '/M_EchoArt')
for key, part in INFO['parts'].items():
    path = FOLDER + '/MI_Art_' + key
    mi = unreal.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'MI_Art_' + key, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    ml.set_material_instance_parent(mi, master)
    # The same values art_materials.py gives every part.
    area_mask = {'风铃院': (1, 0, 0, 0), '落叶院': (0, 1, 0, 0), '镜水院': (0, 0, 1, 0)}.get(part['area'], (0, 0, 0, 1))
    ml.set_material_instance_vector_parameter_value(mi, 'RestoreMask', unreal.LinearColor(*area_mask))
    for name, source in (('RestoredA', part['restored'][0]), ('RestoredB', part['restored'][1]), ('SilentA', part['silent'][0]), ('SilentB', part['silent'][1])):
        ml.set_material_instance_vector_parameter_value(mi, name, linear(source))
    for name, value in (('Roughness', max(part['rough'], 0.1)), ('Metallic', part['metal']), ('SelfGlow', part['emit']), ('PatchSize', max(part['clayScale'] * 5, 60.0)),
                        ('ClayScale', max(part['clayScale'], 1.0)), ('ClayAmount', part['clay'] * SLIDERS['clay']), ('GrainScale', 3.0), ('Grain', part['grain'] * SLIDERS['grain']),
                        ('EmissiveMinZ', 1e7 if key in NEVER_GLOW else -1e6)):
        ml.set_material_instance_scalar_parameter_value(mi, name, value)
    EAL.save_loaded_asset(mi)
log('part materials for props: %s' % ', '.join(INFO['parts']))


# ---------------------------------------------------------------- Meshes
def set_normals(dm, normals):
    """Keeps the sample's normals so hard and soft edges match it."""
    if not hasattr(unreal.GeometryScript_Normals, 'set_mesh_per_vertex_normals'):
        return False
    unreal.GeometryScript_Normals.set_mesh_per_vertex_normals(dm, L.convert_array_to_vector_list([unreal.Vector(*n) for n in normals]))
    return True


def build_mesh(name, verts, normals, grad, tris, slots, parts, collide=True):
    dm = unreal.DynamicMesh()
    points = [unreal.Vector(verts[i], verts[i + 1], verts[i + 2]) for i in range(0, len(verts), 3)]
    dm, _ = EDIT.add_vertices_to_mesh(dm, L.convert_array_to_vector_list(points))
    # The sample exports triangles reversed for UE; GeometryScript already turns them, so put them back.
    dm, _ = EDIT.add_triangles_to_mesh(dm, L.convert_array_to_triangle_list([unreal.IntVector(tris[i], tris[i + 2], tris[i + 1]) for i in range(0, len(tris), 3)]))
    MAT.enable_material_i_ds(dm)
    MAT.set_all_triangle_material_i_ds(dm, L.convert_array_to_index_list(slots))
    VC.set_mesh_per_vertex_colors(dm, L.convert_array_to_color_list([unreal.LinearColor(g, g, g, 1) for g in grad]))
    kept = set_normals(dm, [normals[i:i + 3] for i in range(0, len(normals), 3)])
    path = MESHES + '/' + name
    if EAL.does_asset_exist(path):
        mesh = unreal.load_asset(path)
    else:
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.set_editor_property('enable_recompute_normals', not kept)
        options.set_editor_property('enable_recompute_tangents', True)
        mesh, _ = NEW.create_new_static_mesh_asset_from_mesh(dm, path, options)
    write = unreal.GeometryScriptCopyMeshToAssetOptions()
    write.set_editor_property('replace_materials', True)
    write.set_editor_property('new_materials', [material(p) for p in parts])
    write.set_editor_property('new_material_slot_names', list(parts))
    write.set_editor_property('enable_recompute_normals', not kept)
    write.set_editor_property('enable_recompute_tangents', True)
    GS.copy_mesh_to_static_mesh(dm, mesh, write, unreal.GeometryScriptMeshWriteLOD(), True)
    # Meshes written this way come out with collision off on every section, and the commandlet cannot switch it on,
    # so props people walk on or bump into get simple collision built from COLLIDERS below instead.
    EAL.save_loaded_asset(mesh)
    return mesh, kept


def prism(bottom, top):
    """A closed convex piece from matching outlines at its bottom and top, as points and triangles."""
    n = len(bottom)
    points = list(bottom) + list(top)
    tris = [(0, i + 1, i) for i in range(1, n - 1)] + [(n, n + i, n + i + 1) for i in range(1, n - 1)]
    for i in range(n):
        j = (i + 1) % n
        tris += [(i, j, n + j), (i, n + j, n + i)]
    return points, tris


def box(x0, x1, y0, y1, z0, z1):
    return prism([(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)])


def column(cx, cy, r, z0, z1, sides=12):
    ring = [(cx + r * math.cos(2 * math.pi * i / sides), cy + r * math.sin(2 * math.pi * i / sides)) for i in range(sides)]
    return prism([(x, y, z0) for x, y in ring], [(x, y, z1) for x, y in ring])


def set_collision(mesh, pieces):
    """Simple collision: one convex hull per piece. Player movement uses simple collision."""
    dm = unreal.DynamicMesh()
    for points, tris in pieces:
        base = unreal.GeometryScript_MeshQueries.get_vertex_count(dm)
        dm, _ = EDIT.add_vertices_to_mesh(dm, L.convert_array_to_vector_list([unreal.Vector(*p) for p in points]))
        dm, _ = EDIT.add_triangles_to_mesh(dm, L.convert_array_to_triangle_list([unreal.IntVector(a + base, b + base, c + base) for a, b, c in tris]))
    options = unreal.GeometryScriptCollisionFromMeshOptions()
    options.set_editor_property('emit_transaction', False)
    options.set_editor_property('method', unreal.GeometryScriptCollisionGenerationMethod.CONVEX_HULLS)
    options.set_editor_property('simplify_hulls', False)
    options.set_editor_property('auto_detect_spheres', False)
    options.set_editor_property('auto_detect_capsules', False)
    options.set_editor_property('remove_fully_contained_shapes', False)
    unreal.GeometryScript_Collision.set_static_mesh_collision_from_mesh(dm, mesh, options, unreal.GeometryScriptSetStaticMeshCollisionOptions())
    body = mesh.get_editor_property('body_setup')
    body.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    count = unreal.GeometryScript_Collision.get_simple_collision_shape_count(unreal.GeometryScript_Collision.get_simple_collision_from_static_mesh(mesh))
    EAL.save_loaded_asset(mesh)
    log('%s simple collision: %d shapes from %d pieces' % (mesh.get_name(), count, len(pieces)))


def load_prop(name):
    return json.load(open(os.path.join(PROPS, name + '.json'), encoding='utf-8'))


built, normals_kept = {}, True
for file_name in sorted(os.listdir(PROPS)):
    if not file_name.startswith('SM_Art'):
        continue
    d = load_prop(file_name[:-5])
    built[d['name']], kept = build_mesh(d['name'], d['verts'], d['normals'], d['grad'], d['tris'], d['slots'], d['parts'])
    normals_kept = normals_kept and kept

# The chime faces the other way in the level: its arm reaches over the walkway from the bridge's side.
d = load_prop('SM_ArtChime')
turned_v = [(-v if i % 3 < 2 else v) for i, v in enumerate(d['verts'])]
turned_n = [(-v if i % 3 < 2 else v) for i, v in enumerate(d['normals'])]
built['SM_ArtChime'], _ = build_mesh('SM_ArtChime', turned_v, turned_n, d['grad'], d['tris'], d['slots'], d['parts'], collide=False)

# A leaf about 9 by 22 cm for the built-in leaf effect, the same shape as the sample's.
def quad(a, c, b, t):
    return tuple((1 - t) ** 2 * a[k] + 2 * (1 - t) * t * c[k] + t * t * b[k] for k in range(2))


outline = [quad((0, -9.6), (8.8, 0), (0, 12.8), i / 12) for i in range(12)] + [quad((0, 12.8), (-8.8, 0), (0, -9.6), i / 12) for i in range(12)]
leaf_v = [0.0, 0.0, 0.0]
for x, y in outline:
    leaf_v += [x, y, 0.0]
leaf_t = []
for i in range(len(outline)):
    # Listed in the sample's order, which build_mesh turns.
    leaf_t += [0, 1 + (i + 1) % len(outline), 1 + i]
leaf_n = [0.0, 0.0, 1.0] * (len(outline) + 1)
built['SM_ArtLeafBit'], _ = build_mesh('SM_ArtLeafBit', leaf_v, leaf_n, [0.5] * (len(outline) + 1), leaf_t, [0] * len(outline), ['fallenLeaf'], collide=False)
log('prop meshes %d, sample normals kept %s' % (len(built), normals_kept))

# ---------------------------------------------------------------- Collision for what people walk on or bump into
# The arched bridge: its deck in 28 sloped slabs following the walking surface, and a low wall along each railing.
d = load_prop('SM_ArtBridge')
v, tris, slots = d['verts'], d['tris'], d['slots']
deck_points = {}
for t in range(len(slots)):
    if slots[t] != 0:
        continue
    p = [v[tris[t * 3 + k] * 3:tris[t * 3 + k] * 3 + 3] for k in range(3)]
    # Walking-surface triangles span the deck from rail to rail and face up or down; the highest of them is the deck.
    if max(q[0] for q in p) - min(q[0] for q in p) < 150:
        continue
    e1, e2 = [p[1][a] - p[0][a] for a in range(3)], [p[2][a] - p[0][a] for a in range(3)]
    n = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
    if abs(n[2]) < 0.5 * math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2):
        continue
    for q in p:
        deck_points.setdefault(round(q[1] / 10), []).append(q[2])
ys = sorted(deck_points)


def deck_top(y):
    near = [k for k in ys if abs(k * 10 - y) <= 25] or [min(ys, key=lambda k: abs(k * 10 - y))]
    return max(max(deck_points[k]) for k in near)


end = max(abs(ys[0]), abs(ys[-1])) * 10 - 6
pieces = []
for i in range(28):
    ya, yb = -end + 2 * end * i / 28, -end + 2 * end * (i + 1) / 28
    za, zb = deck_top(ya), deck_top(yb)
    pieces.append(prism([(-258, ya, za - 30), (258, ya, za - 30), (258, yb, zb - 30), (-258, yb, zb - 30)], [(-258, ya, za), (258, ya, za), (258, yb, zb), (-258, yb, zb)]))
    for x0, x1 in ((-266, -250), (250, 266)):
        pieces.append(prism([(x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb)], [(x0, ya, za + 95), (x1, ya, za + 95), (x1, yb, zb + 95), (x0, yb, zb + 95)]))
log('bridge deck top: ends %.0f, middle %.0f' % (deck_top(-end), deck_top(0)))
set_collision(built['SM_ArtBridge'], pieces)
set_collision(built['SM_ArtLanding'], [column(0, 0, 450, -60, 0, 32)])
set_collision(built['SM_ArtBridgeGate'], [column(-335, 0, 33, -400, 466), column(335, 0, 33, -400, 466), box(-432, 432, -34, 34, 500, 572), box(-350, 350, -22, 22, 417, 443)])


# ---------------------------------------------------------------- DA_EchoArt
art = unreal.load_asset('/Game/LEVEL/Echo/DA_EchoArt')


def set_part(name, mesh, keep_material=False, scale=(1, 1, 1), offset=(0, 0, 0)):
    part = art.get_editor_property(name)
    part.set_editor_property('mesh', mesh)
    if not keep_material:
        # Empty keeps the mesh's own slots: stone, symbol and glow each wear their part's material.
        part.set_editor_property('material', None)
    part.set_editor_property('scale', unreal.Vector(*scale))
    part.set_editor_property('offset', unreal.Vector(*offset))
    art.set_editor_property(name, part)


set_part('slot_wind', built['SM_ArtSlotWind'])
set_part('slot_wood', built['SM_ArtSlotWood'])
set_part('slot_water', built['SM_ArtSlotWater'])
set_part('pillar', built['SM_ArtPillar'])
curtain = art.get_editor_property('water_curtain')
curtain.set_editor_property('mesh', built['SM_ArtCurtain'])
art.set_editor_property('water_curtain', curtain)
# Echoes keep the 100-unit size of the sphere they replace, so the game's scales stay.
set_part('echo_orb', built['SM_ArtEchoOrb'], keep_material=True, scale=(0.45, 0.45, 0.45))
set_part('carried_orb', built['SM_ArtEchoOrb'], keep_material=True, scale=(0.16, 0.16, 0.16))
set_part('echo_ripple', built['SM_ArtEchoRipple'])

# ---------------------------------------------------------------- The level
les.load_level('/Game/LEVEL/HuiXiangYuan')
actors = eas.get_all_level_actors()

# Some court models were made inside out: their faces point inwards. Two-sided materials hide it, but collision only
# blocks from the front, so the player sinks through the wood court's lawns and the water court's lotus leaves.
# A closed model with a negative volume is inside out, unless every actor using it is mirrored (a negative scale turns it
# back). Turning the triangles round keeps the shape, slots and vertex colours.
Q = unreal.GeometryScript_MeshQueries
mirrored_only = {}
for a in actors:
    if a.get_class().get_name() != 'StaticMeshActor' or not a.static_mesh_component.static_mesh:
        continue
    if a.static_mesh_component.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION:
        continue
    s = a.get_actor_scale3d()
    path = a.static_mesh_component.static_mesh.get_path_name()
    mirrored_only[path] = mirrored_only.get(path, True) and s.x * s.y * s.z < 0
turned = []
for path, mirrored in sorted(mirrored_only.items()):
    if mirrored or not path.startswith('/Game/LEVEL/') or '/Echo/' in path:
        continue
    mesh = unreal.load_asset(path.split('.')[0])
    dm = unreal.DynamicMesh()
    dm, _ = GS.copy_mesh_from_static_mesh_v2(mesh, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD(), True)
    _, volume = Q.get_mesh_volume_area(dm)
    if not Q.get_is_closed_mesh(dm) or volume >= 0:
        continue
    unreal.GeometryScript_Normals.flip_normals(dm)
    keep = unreal.GeometryScriptCopyMeshToAssetOptions()
    keep.set_editor_property('replace_materials', False)
    GS.copy_mesh_to_static_mesh(dm, mesh, keep, unreal.GeometryScriptMeshWriteLOD(), True)
    EAL.save_loaded_asset(mesh)
    turned.append(mesh.get_name())
log('inside-out models turned round: %d %s' % (len(turned), ', '.join(turned)))


def find(label):
    return next((a for a in actors if a.get_actor_label() == label), None)


def spawn_mesh(mesh, location, rotation):
    """spawn_actor_from_object crashes in a commandlet (no placement factories), so spawn the class and set the mesh."""
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, location, rotation)
    actor.static_mesh_component.set_static_mesh(mesh)
    return actor


def ends(actor):
    """Both ends and the top height of a walkway box made by build_garden.py."""
    loc, scale = actor.get_actor_location(), actor.get_actor_scale3d()
    forward = actor.get_actor_forward_vector()
    half = scale.x * 50
    top = loc.z + scale.z * 50
    return [unreal.Vector(loc.x + forward.x * half, loc.y + forward.y * half, top), unreal.Vector(loc.x - forward.x * half, loc.y - forward.y * half, top)]


def place_walkway(actor, a, b):
    length = math.hypot(b.x - a.x, b.y - a.y)
    scale = actor.get_actor_scale3d()
    actor.set_actor_location(unreal.Vector((a.x + b.x) / 2, (a.y + b.y) / 2, a.z - scale.z * 50), False, False)
    actor.set_actor_scale3d(unreal.Vector(length / 100, scale.y, scale.z))


# The long bridge: the arched bridge in the middle of the walkway, flat walkway before and after, overlapping 20 cm.
road, road2 = find('雾桥'), find('雾桥_2')
points = ends(road) + (ends(road2) if road2 else [])
a, b = max(((p, q) for p in points for q in points), key=lambda pq: math.hypot(pq[0].x - pq[1].x, pq[0].y - pq[1].y))
top = a.z
direction = unreal.Vector(b.x - a.x, b.y - a.y, 0)
total = math.hypot(direction.x, direction.y)
ux, uy = direction.x / total, direction.y / total
centre = unreal.Vector((a.x + b.x) / 2, (a.y + b.y) / 2, top)
span = INFO['longBridge']
bridge_box = built['SM_ArtBridge'].get_bounding_box()
half = (bridge_box.max.y - bridge_box.min.y) / 2
road_yaw = math.degrees(math.atan2(uy, ux))
if not road2:
    road2 = spawn_mesh(road.static_mesh_component.static_mesh, road.get_actor_location(), road.get_actor_rotation())
    road2.set_actor_label('雾桥_2')
    road2.set_folder_path(road.get_folder_path())
    road2.set_actor_scale3d(road.get_actor_scale3d())
    road2.static_mesh_component.set_material(0, road.static_mesh_component.get_material(0))
    parent = road.get_attach_parent_actor()
    if parent:
        road2.attach_to_actor(parent, '', unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)
place_walkway(road, a, unreal.Vector(centre.x - ux * (half - 20), centre.y - uy * (half - 20), top))
place_walkway(road2, unreal.Vector(centre.x + ux * (half - 20), centre.y + uy * (half - 20), top), b)
bridge = find('雾桥_拱桥')
if not bridge:
    bridge = spawn_mesh(built['SM_ArtBridge'], centre, unreal.Rotator(0, 0, 0))
    bridge.set_actor_label('雾桥_拱桥')
    bridge.set_folder_path(road.get_folder_path())
bridge.static_mesh_component.set_static_mesh(built['SM_ArtBridge'])
# The mesh runs along its Y axis.
bridge.set_actor_location_and_rotation(centre, unreal.Rotator(0, 0, road_yaw - 90), False, False)

# The gate: one model in place of the two posts and the beam.
gate, east, beam = find('雾桥拱门') or find('雾桥拱门_西'), find('雾桥拱门_东'), find('雾桥拱门_顶')
gate_at = gate.get_actor_location()
if east:
    other = east.get_actor_location()
    gate_at = unreal.Vector((gate_at.x + other.x) / 2, (gate_at.y + other.y) / 2, top)
for extra in (east, beam):
    if extra:
        eas.destroy_actor(extra)
gate.set_actor_label('雾桥拱门')
gate.static_mesh_component.set_static_mesh(built['SM_ArtBridgeGate'])
for i in range(gate.static_mesh_component.get_num_materials()):
    gate.static_mesh_component.set_material(i, None)
gate.set_actor_scale3d(unreal.Vector(1, 1, 1))
gate.set_actor_location_and_rotation(unreal.Vector(gate_at.x, gate_at.y, top), unreal.Rotator(0, 0, road_yaw - 90), False, False)

# The landing at the water court bridge head: the model's origin is the centre of its walking surface.
landing = find('镜水院桥头平台') or find('镜水院桥头_占位')
comp = landing.static_mesh_component
if comp.static_mesh != built['SM_ArtLanding']:
    loc, scale = landing.get_actor_location(), landing.get_actor_scale3d()
    landing.set_actor_location(unreal.Vector(loc.x, loc.y, loc.z + scale.z * 50), False, False)
landing.set_actor_label('镜水院桥头平台')
comp.set_static_mesh(built['SM_ArtLanding'])
for i in range(comp.get_num_materials()):
    comp.set_material(i, None)
landing.set_actor_scale3d(unreal.Vector(1, 1, 1))

# The chime stands 2 m along the listening point's +X, on the walkway, with its arm reaching back over the point.
# The marker turns with its actor, so this holds however the point is turned; it stands to the side while +X crosses the walkway.
lesson = next((x for x in actors if x.get_class().get_name() == 'EchoTutorialPoint'), None)
if lesson:
    at, forward = lesson.get_actor_location(), lesson.get_actor_forward_vector()
    target = unreal.Vector(at.x + forward.x * 200, at.y + forward.y * 200, top)
    local = lesson.get_actor_transform().inverse_transform_location(target)
    set_part('tutorial_marker', built['SM_ArtChime'], offset=(local.x, local.y, local.z))
    log('chime offset %.0f %.0f %.0f, along the walkway %.2f (0 means to its side)' % (local.x, local.y, local.z, abs(forward.x * ux + forward.y * uy)))
EAL.save_loaded_asset(art)

# Chevrons on the island floor around the diverter, pointing at the fountain and the two pillars.
for old in [x for x in actors if x.get_actor_label().startswith('Diverter_刻痕')]:
    eas.destroy_actor(old)
region = next((x for x in actors if x.get_class().get_name() == 'EchoWaterRegion'), None)
diverter = region.get_editor_property('diverter') if region else None
marks = 0
if diverter:
    pivot = diverter.get_actor_location()
    ignore = [diverter] + list(diverter.get_attached_actors())
    targets = [region.get_editor_property('centre_target')] + [x for x in actors if x.get_class().get_name() == 'EchoPillar']
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    sample = [s['at'] for s in INFO['spots'] if s['name'] == 'SM_ArtDiverterMark']
    for target in [t for t in targets if t]:
        to = target.get_actor_location()
        d = math.hypot(to.x - pivot.x, to.y - pivot.y)
        dx, dy = (to.x - pivot.x) / d, (to.y - pivot.y) / d
        x, y = pivot.x + dx * 230, pivot.y + dy * 230
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, pivot.z + 150), unreal.Vector(x, y, pivot.z - 600), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ignore, unreal.DrawDebugTrace.NONE, True)
        z = hit.to_tuple()[4].z if hit and hit.to_tuple()[0] else None
        if z is None and sample:
            # No physics in this editor world: the sample's height, which matches while the court sits where build_garden.py put it.
            z = min(sample, key=lambda s: math.hypot(s[0] - x, s[1] - y))[2]
        if z is None:
            continue
        mark = spawn_mesh(built['SM_ArtDiverterMark'], unreal.Vector(x, y, z + 0.5), unreal.Rotator(0, 0, math.degrees(math.atan2(dy, dx)) - 90))
        marks += 1
        mark.set_actor_label('Diverter_刻痕_%d' % marks)
        mark.set_folder_path(diverter.get_folder_path())
        mark.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        mark.attach_to_actor(region, '', unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)
        log('mark %d at %.0f %.0f %.0f (%s)' % (marks, x, y, z, 'traced' if hit and hit.to_tuple()[0] else 'sample height'))

les.save_current_level()
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
log('props placed: bridge %.0f cm at %.0f %.0f %.0f, walkway top %.0f, gate at %.0f %.0f, marks %d' % (half * 2, centre.x, centre.y, centre.z, top, gate_at.x, gate_at.y, marks))
