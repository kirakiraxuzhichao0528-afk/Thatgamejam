# Rebuilds the puzzle wiring of the three court test levels and the merged garden level.
# This deletes the merged level and recreates it from `test`, so everything placed by hand there is lost.
# Run with ECHO_REBUILD=1: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/build_garden.py -unattended -nop4 -nosplash
import math
import os
import unreal

# Art may have placed things by hand, so a plain run must never overwrite them.
if os.environ.get('ECHO_REBUILD') != '1':
    unreal.log_error('TWR refused: this script overwrites work done in the editor. Set ECHO_REBUILD=1 to run it on purpose.')
    raise SystemExit(1)

EAL = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
V = unreal.Vector
GREY = unreal.load_asset('/Game/LEVEL/Tower1/Materials/MI_TowerBody')
CUBE = unreal.load_asset('/Engine/BasicShapes/Cube')
CYLINDER = unreal.load_asset('/Engine/BasicShapes/Cylinder')
ECHO_CLASSES = ('EchoWindRegion', 'EchoWoodRegion', 'EchoWaterRegion', 'EchoListenPoint', 'EchoRotaryDevice', 'EchoTreeNode',
                'EchoFloat', 'EchoPillar', 'EchoBellTower', 'EchoDeliverySlot', 'EchoTutorialPoint')
SKIP_LABELS = ('Floor', 'SM_SkySphere')
MERGED = '/Game/LEVEL/HuiXiangYuan'
ATTACHED_CLASSES = ('StaticMeshActor', 'PlantActor')
MERGED_RESET_Z = 100.0  # standing on the floor below counts as having fallen; the player returns to safe ground


def log(s):
    unreal.log('TWR ' + s)


def echo_class(name):
    return unreal.load_class(None, '/Script/that.' + name)


class Court:
    """Scene actors of one court, plus the placement that maps court coordinates to the level."""

    def __init__(self, actors, yaw=0.0, offset=(0.0, 0.0, 0.0), folder='Echo', reset_below_z=-500.0):
        self.actors = actors
        self.reset_below_z = reset_below_z
        self.yaw = yaw
        self.offset = offset
        self.folder = folder
        self.spawned = []

    def p(self, x, y, z):
        c, s = math.cos(math.radians(self.yaw)), math.sin(math.radians(self.yaw))
        return V(x * c - y * s + self.offset[0], x * s + y * c + self.offset[1], z + self.offset[2])

    def pick(self, *labels):
        missing = [l for l in labels if l not in self.actors]
        if missing:
            raise RuntimeError('missing actors %s' % missing)
        return [self.actors[l] for l in labels]

    def prefixed(self, prefix):
        return [a for l, a in self.actors.items() if l.startswith(prefix)]

    def spawn(self, name, at, label, **props):
        a = eas.spawn_actor_from_class(echo_class(name), self.p(*at), unreal.Rotator(0, 0, 0))
        a.set_actor_label(label)
        a.set_folder_path(self.folder)
        for k, v in props.items():
            a.set_editor_property(k, v)
        self.spawned.append(a)
        return a

    def line(self, *pts):
        # Route points are stored relative to the region, which sits at the court's origin.
        l = unreal.EchoPolyline()
        l.set_editor_property('points', [V(*q) for q in pts])
        return l

    def region(self, name, label):
        r = eas.spawn_actor_from_class(echo_class(name), self.p(0, 0, 0), unreal.Rotator(0, 0, self.yaw))
        r.set_actor_label(label)
        r.set_folder_path(self.folder)
        return r

    def attach_all_to(self, region):
        """Hangs the court from its region actor, so dragging that one actor moves or turns the whole court."""
        for a in list(self.actors.values()) + self.spawned:
            label = a.get_actor_label()
            kind = a.get_class().get_name()
            if a.get_attach_parent_actor() or label in SKIP_LABELS or not (kind in ATTACHED_CLASSES or kind.startswith('Echo')):
                continue
            attach(a, region)


def attach(child, parent):
    rule = unreal.AttachmentRule.KEEP_WORLD
    child.attach_to_actor(parent, 'None', rule, rule, rule, False)


def movable(items):
    for a in items:
        a.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)


def no_collision(items):
    for a in items:
        a.static_mesh_component.set_collision_profile_name('NoCollision')


def group(items):
    g = unreal.EchoActorGroup()
    g.set_editor_property('actors', items)
    return g


def restore(items, color):
    g = unreal.EchoRestoreGroup()
    g.set_editor_property('actors', items)
    g.set_editor_property('color', unreal.LinearColor(color[0], color[1], color[2], 1))
    return g


def region_common(court, r, rid, echo, entry, extent, play_radius):
    # These points are relative to the region actor, whose axes follow the court.
    r.set_editor_property('region_id', rid)
    r.set_editor_property('play_radius', play_radius)
    r.set_editor_property('echo_location', V(*echo))
    r.set_editor_property('entry_center', V(*entry))
    r.set_editor_property('entry_extent', V(*extent))
    r.set_editor_property('reset_below_z', court.reset_below_z)


# ---------------------------------------------------------------- 风铃院
def wire_wind(c):
    r = c.region('EchoWindRegion', 'Region_风铃院')
    region_common(c, r, 'Wind', (320, 1500, 120), (-250, -1300, 100), (450, 450, 250), 2800.0)
    vanes = []
    for letter, at, labels, core in (
        ('A', (-648, -973, 160), ['Circle_012', 'Circle_013', 'Circle_014', 'Circle_015', 'Cylinder_016', 'Cylinder_017', 'Cylinder_018', 'Cylinder_019', 'Cone_003'], 'Cone_003'),
        ('B', (546, -543, 160), ['Circle_008', 'Circle_009', 'Circle_010', 'Circle_011', 'Cylinder_011', 'Cylinder_012', 'Cylinder_013', 'Cylinder_014', 'Cone_002'], 'Cone_002'),
        ('C', (-712, 252, 160), ['Circle_004', 'Circle_005', 'Circle_006', 'Circle_007', 'Cylinder_005', 'Cylinder_006', 'Cylinder_008', 'Cylinder_009', 'Cone_001'], 'Cone_001'),
        ('D', (661, 1054, 160), ['Circle', 'Circle_001', 'Circle_002', 'Circle_003', 'Cylinder', 'Cylinder_001', 'Cylinder_002', 'Cylinder_003', 'Cone'], 'Cone'),
    ):
        parts = c.pick(*labels)
        movable(parts)
        vane = c.spawn('EchoRotaryDevice', at, 'Vane_' + letter, region=r, turning_actors=parts, core_actors=c.pick(core), interact_radius=430.0)
        for part in parts:
            attach(part, vane)
        vanes.append(vane)
    r.set_editor_property('vanes', vanes)
    hub = 190
    r.set_editor_property('flow_segments', [
        c.line((-250, -1100, 150), (-450, -1050, 170), (-648, -973, hub)),
        c.line((-648, -973, hub), (-172, -633, 230), (546, -543, hub)),
        c.line((546, -543, hub), (52, 32, 260), (-712, 252, hub)),
        c.line((-712, 252, hub), (-85, 750, 300), (661, 1054, hub)),
        c.line((661, 1054, hub), (320, 1500, 150)),
    ])
    groups = []
    for labels in (
        ['Sphere_007', 'Circle_023', 'Circle_024', 'Circle_025', 'Plane_006', 'Plane_007', 'Cylinder_027', 'Icosphere_002', 'Torus_002'],
        ['Sphere_001', 'Circle_019', 'Circle_021', 'Circle_022', 'Plane_004', 'Plane_005', 'Cylinder_026', 'Icosphere_001', 'Torus_001'],
        ['Sphere', 'Circle_016', 'Circle_017', 'Circle_018', 'Plane_002', 'Plane_003', 'Cylinder_020', 'Cylinder_021', 'Cylinder_022', 'Cylinder_023', 'Cylinder_024', 'Cylinder_025', 'Icosphere', 'Torus'],
    ):
        parts = c.pick(*labels)
        movable(parts)
        no_collision(parts)
        groups.append(group(parts))
    r.set_editor_property('chime_groups', groups)
    # This court's model has no separate flowers or grass; its pines are the plants the wind moves.
    pines = c.prefixed('PIN_XIU')
    movable(pines)
    r.set_editor_property('sway_actors', pines)
    r.set_editor_property('restore_groups', [
        restore(c.pick('Plane'), (0.42, 0.62, 0.32)),
        restore(c.pick('Plane_001'), (0.86, 0.74, 0.52)),
        restore(c.pick('gongmen', 'gongmen_003', 'gongmen_004'), (0.88, 0.82, 0.66)),
        restore(c.prefixed('PIN_XIU'), (0.2, 0.42, 0.24)),
    ])
    c.spawn('EchoListenPoint', (-250, -1100, 100), 'Listen_风铃院', region=r, interact_radius=260.0)
    c.attach_all_to(r)


# ---------------------------------------------------------------- 落叶院
def wire_wood(c):
    r = c.region('EchoWoodRegion', 'Region_落叶院')
    region_common(c, r, 'Wood', (0, -240, 290), (0, 0, 200), (1200, 1200, 250), 2300.0)
    # Fallen leaves lying on each tree's platform glow together with its crown.
    leaves = []
    for label, a in c.actors.items():
        if label.startswith('Circle_0') and label not in ('Circle_001', 'Circle_002', 'Circle_018', 'Circle_019', 'Circle_020'):
            leaves.append((a, a.get_actor_bounds(False)[0]))
    nodes = []
    for num, (x, y), label in ((1, (0, -1148), '树_005'), (2, (825, -808), '树_007'), (3, (1122, 0), '树_003'), (4, (832, 800), '树_002'),
                               (5, (-12, 1152), '树_001'), (6, (-822, 806), '树_004'), (7, (-1133, 0), '树_006'), (8, (-810, -823), '树_008')):
        at = c.p(x, y, 195)
        ground = [a for a, o in leaves if math.hypot(o.x - at.x, o.y - at.y) < 430]
        tree = c.spawn('EchoTreeNode', (x, y, 195), 'Tree_%02d' % num, region=r, number=num, tree_actors=c.pick(label), ground_actors=ground)
        for part in c.pick(label) + ground:
            attach(part, tree)
        nodes.append(tree)
        log('tree %d leaves %d' % (num, len(ground)))
    r.set_editor_property('trees', nodes)
    # Art slot for the ground pattern: the central lawn.
    r.set_editor_property('ground_pattern_actors', c.pick('Circle'))
    # The three hanging rings would otherwise stop the player walking onto the central listening stand.
    no_collision(c.pick('Circle_018', 'Circle_019', 'Circle_020'))
    r.set_editor_property('restore_groups', [
        restore(c.pick('Circle'), (0.45, 0.62, 0.3)),
        restore(c.pick('Plane_013', 'Plane_014', 'Plane_015', 'Plane_016'), (0.5, 0.66, 0.34)),
        restore(c.pick('Plane', 'Plane_002', 'Plane_003', 'Plane_005', 'Plane_006', 'Plane_007', 'Plane_009', 'Plane_010'), (0.88, 0.76, 0.5)),
        restore(c.prefixed('树_'), (0.78, 0.56, 0.24)),
    ])
    c.spawn('EchoListenPoint', (0, 0, 190), 'Listen_落叶院', region=r, interact_radius=540.0)
    return r


def spawn_wood_props(c):
    mush = unreal.load_asset('/Game/LEVEL/Echo/Meshes/SM_Mushroom')
    grass = unreal.load_asset('/Game/LEVEL/Echo/Meshes/SM_Grass')
    for mesh, label, x, y, yaw in ((mush, '蘑菇', -420, 1250, 20), (mush, '蘑菇', -360, 1180, 140), (mush, '蘑菇', -500, 1170, 260),
                                   (grass, '草', -300, 1300, 0), (grass, '草', -560, 1260, 70), (grass, '草', -430, 1090, 150), (grass, '草', -250, 1150, 230)):
        p = eas.spawn_actor_from_class(unreal.StaticMeshActor, c.p(x, y, 128.6), unreal.Rotator(0, 0, yaw + c.yaw))
        p.static_mesh_component.set_static_mesh(mesh)
        p.set_actor_scale3d(V(10, 10, 10))
        p.set_actor_label(label)
        p.set_folder_path('Props')
        p.static_mesh_component.set_collision_profile_name('NoCollision')
        c.spawned.append(p)


# ---------------------------------------------------------------- 镜水院
PIVOT = (162, -189)
LOTUS_REST = 136.0  # height of a lowered leaf's walking surface in the court


def wire_water(c):
    r = c.region('EchoWaterRegion', 'Region_镜水院')
    # The echo appears at the head of the entrance bridge, which is also the only way out (planner's reply, 2026-11-04).
    region_common(c, r, 'Water', (-40, -1480, 230), (-40, -1700, 200), (500, 300, 250), 2300.0)
    # The big disc is the water surface. The walking route is this landing, then the row of lotus leaves
    # from the model that leads to the central island, then the two boardwalks on posts.
    water = c.pick('Cylinder_004')
    r.set_editor_property('water_actors', water)
    landing = eas.spawn_actor_from_class(unreal.StaticMeshActor, c.p(-40, -1560, 126), unreal.Rotator(0, 0, 0))
    landing.static_mesh_component.set_static_mesh(CYLINDER)
    landing.static_mesh_component.set_material(0, GREY)
    landing.static_mesh_component.set_collision_profile_name('BlockAll')
    landing.set_actor_scale3d(V(450 / 50, 450 / 50, 0.1))
    landing.set_actor_label('镜水院桥头_占位')
    landing.set_folder_path('Props')
    c.spawned.append(landing)
    parts = c.pick('Cube_045', 'Cube_053')
    movable(parts)
    # State 0 centre, 1 left, 2 right. The game points the head at the central fountain or the bank receiving water.
    diverter = c.spawn('EchoRotaryDevice', (PIVOT[0], PIVOT[1], 235), 'Diverter_分流机关', region=r, turning_actors=parts,
                       core_actors=c.pick('Cube_045'), interact_radius=350.0, shortest_turn=True)
    for part in parts:
        attach(part, diverter)
    r.set_editor_property('diverter', diverter)
    r.set_editor_property('centre_target', c.pick('Cylinder_007')[0])

    def floats(prefix, spots):
        out = []
        for i, (x, y, top) in enumerate(spots):
            # Lowered, the leaves rest on the water; raised, they make a stair from the boardwalk over the curtain.
            out.append(c.spawn('EchoFloat', (x, y, LOTUS_REST), '%s_%d' % (prefix, i + 1), raised_offset=V(0, 0, top - LOTUS_REST), radius=110.0))
        return out

    left = floats('Float_左', [(-370, -384, 230), (-595, -466, 330), (-820, -549, 430)])
    # Clear of the tall leaves over this boardwalk (Circle_012, Circle_022), so the player's head has room on each step.
    right = floats('Float_右', [(815, -265, 230), (1020, -135, 330), (965, 110, 430)])
    r.set_editor_property('left_floats', left)
    r.set_editor_property('right_floats', right)
    r.set_editor_property('left_pillar', c.spawn('EchoPillar', (-1102, -652, 297), 'Pillar_左', region=r, required_float=left[-1], side_id='WaterLeft',
                                                  barrier_radius=270.0, barrier_lowered_top=103.0, barrier_raised_top=323.0, barrier_bottom=-197.0))
    r.set_editor_property('right_pillar', c.spawn('EchoPillar', (1127, 326, 223), 'Pillar_右', region=r, required_float=right[-1], side_id='WaterRight',
                                                   barrier_radius=240.0, barrier_lowered_top=177.0, barrier_raised_top=397.0, barrier_bottom=-123.0))
    r.set_editor_property('flow_segments', [
        c.line((180, -325, 240), (-10, -768, 240), (-100, -530, 240), (27, -179, 240), (-636, -148, 240), (-580, -361, 240), (-868, -371, 240), (-828, -537, 240), (-1000, -620, 260)),
        c.line((235, -73, 225), (313, -255, 225), (770, -282, 225), (697, -100, 225), (958, 100, 225), (882, 276, 225), (1050, 310, 235)),
        c.line((-1000, -620, 240), (-40, -1480, 235), (1050, 310, 240)),
    ])
    r.set_editor_property('restore_groups', [
        restore(c.pick('Cylinder_004'), (0.34, 0.56, 0.72)),
        restore(c.pick('Plane_001', 'Plane_002'), (0.48, 0.78, 0.96)),
        restore(c.pick('Circle_031', 'Circle_028', 'Circle_027', 'Circle_025', 'Circle_030', 'Circle_023', 'Circle_009', 'Circle_011', 'Circle_007'), (0.42, 0.66, 0.42)),
    ])
    c.spawn('EchoListenPoint', (-40, -560, 190), 'Listen_镜水院', region=r, interact_radius=260.0)
    c.attach_all_to(r)


# ---------------------------------------------------------------- Single-court test levels
def open_court_level(path):
    les.load_level(path)
    rule = unreal.DetachmentRule.KEEP_WORLD
    for a in eas.get_all_level_actors():
        a.detach_from_actor(rule, rule, rule)
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() in ECHO_CLASSES or str(a.get_folder_path()) == 'Props':
            eas.destroy_actor(a)
    return Court({a.get_actor_label(): a for a in eas.get_all_level_actors()})


def save_level(name):
    les.save_current_level()
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log('%s saved' % name)


def tower(at):
    a = eas.spawn_actor_from_class(echo_class('EchoBellTower'), V(*at), unreal.Rotator(0, 0, 0))
    a.set_actor_label('BellTower_钟楼')
    a.set_folder_path('Echo')
    # Three delivery slots at the foot of the tower's front; the tower body reaches about 620 cm from its centre.
    for rid, label, dx in (('Wind', '风', -320.0), ('Wood', '木', 0.0), ('Water', '水', 320.0)):
        slot = eas.spawn_actor_from_class(echo_class('EchoDeliverySlot'), V(at[0] + dx, at[1] + 780.0, at[2]), unreal.Rotator(0, 0, 0))
        slot.set_actor_label('交付槽_' + label)
        slot.set_folder_path('Echo')
        slot.set_editor_property('region_id', rid)
        slot.set_editor_property('tower', a)
        attach(slot, a)
    return a


c = open_court_level('/Game/LEVEL/FengLingYuan')
wire_wind(c)
tower((350, 2900, -60))
save_level('FengLingYuan')

c = open_court_level('/Game/LEVEL/LuoYeYuan')
r = wire_wood(c)
spawn_wood_props(c)
c.attach_all_to(r)
tower((-2600, 2600, 0))
save_level('LuoYeYuan')

c = open_court_level('/Game/LEVEL/JingShuiYuan')
wire_water(c)
tower((0, -3000, 0))
save_level('JingShuiYuan')


# ---------------------------------------------------------------- Merged garden
def snapshot(path):
    """Scene meshes and plants of a court level, independent of the level being open."""
    les.load_level(path)
    meshes, plants = [], []
    for a in eas.get_all_level_actors():
        cls = a.get_class().get_name()
        label = a.get_actor_label()
        if cls == 'StaticMeshActor' and label not in SKIP_LABELS and str(a.get_folder_path()) != 'Props':
            sm = a.static_mesh_component
            if sm.static_mesh:
                meshes.append((label, sm.static_mesh, a.get_actor_transform(), [sm.get_material(i) for i in range(sm.get_num_materials())]))
        elif cls == 'PlantActor':
            props = {k: a.get_editor_property(k) for k in ('trunk_radius', 'trunk_height', 'crown_radius', 'crown_bottom', 'crown_top', 'leaf_speed_multiplier')}
            mesh = [x for x in a.get_components_by_class(unreal.StaticMeshComponent) if x.get_name() == 'Mesh'][0].static_mesh
            plants.append((label, mesh, a.get_actor_location(), props))
    return meshes, plants


def place_court(data, yaw, offset, folder):
    meshes, plants = data
    q = unreal.Transform(V(*offset), unreal.Rotator(0, 0, yaw), V(1, 1, 1))
    court = Court({}, yaw, offset, 'Echo', MERGED_RESET_Z)
    for label, mesh, t, mats in meshes:
        a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(0, 0, 0), unreal.Rotator(0, 0, 0))
        sm = a.static_mesh_component
        sm.set_static_mesh(mesh)
        for i, m in enumerate(mats):
            sm.set_material(i, m)
        sm.set_collision_profile_name('BlockAll')
        a.set_actor_transform(unreal.MathLibrary.compose_transforms(t, q), False, False)
        a.set_actor_label(folder + '_' + label)
        a.set_folder_path(folder)
        court.actors[label] = a
    for label, mesh, loc, props in plants:
        a = eas.spawn_actor_from_class(echo_class('PlantActor'), court.p(loc.x, loc.y, loc.z), unreal.Rotator(0, 0, 0))
        a.set_actor_label(label)
        a.set_folder_path(folder)
        [x for x in a.get_components_by_class(unreal.StaticMeshComponent) if x.get_name() == 'Mesh'][0].set_static_mesh(mesh)
        for k, v in props.items():
            a.set_editor_property(k, v)
        court.actors[label] = a
    return court


def block(mesh, label, at, scale, rot=(0, 0, 0)):
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, V(*at), unreal.Rotator(*rot))
    sm = a.static_mesh_component
    sm.set_static_mesh(mesh)
    sm.set_material(0, GREY)
    sm.set_collision_profile_name('BlockAll')
    a.set_actor_scale3d(V(*scale))
    a.set_actor_label(label)
    a.set_folder_path('Hub')
    return a


def disc(label, radius, top_z, height):
    # The engine cylinder is 100 cm across and tall, with its origin in the middle.
    return block(CYLINDER, label, (0, 0, top_z - height / 2), (radius / 50, radius / 50, height / 100))


def road(label, a, b, width=420.0):
    """Placeholder walkway whose top surface runs from point a to point b."""
    dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    flat = math.hypot(dx, dy)
    length = math.hypot(flat, dz)
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, flat))
    thick = 20.0
    centre = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2 - thick / 2)
    return block(CUBE, label, centre, (length / 100, width / 100, thick / 100), (0, pitch, yaw))


# Layout from the 回响园 reference map: 风铃院 west, 落叶院 north, 镜水院 east, entrance bridge south,
# a ring road around the central terrace, four roads up to it and a short link to each court.
# Court floors sit at the map's heights: wind +6.5 m, wood +4.5 m, water +1.5 m.
HUB_TOP = 800.0
HUB_RADIUS = 1300.0

wind_data = snapshot('/Game/LEVEL/FengLingYuan')
wood_data = snapshot('/Game/LEVEL/LuoYeYuan')
water_data = snapshot('/Game/LEVEL/JingShuiYuan')
log('snapshot meshes wind=%d wood=%d water=%d plants=%d' % (len(wind_data[0]), len(wood_data[0]), len(water_data[0]), len(water_data[1])))

les.load_level('/Game/LEVEL/test')
if EAL.does_asset_exist(MERGED):
    EAL.delete_asset(MERGED)
EAL.duplicate_asset('/Game/LEVEL/test', MERGED)
les.load_level(MERGED)
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == 'TowerEffectActor':
        eas.destroy_actor(a)
    elif a.get_actor_label() == 'Floor':
        s = a.get_actor_scale3d()
        # The mist sea runs out to the horizon. The player sinks through it and is reset below MERGED_RESET_Z.
        a.set_actor_scale3d(V(s.x * 6.0, s.y * 6.0, s.z))
        a.static_mesh_component.set_material(0, unreal.load_asset('/Game/LEVEL/Echo/Materials/MI_EchoMist'))
        a.static_mesh_component.set_collision_profile_name('NoCollision')
        o, e = a.get_actor_bounds(False)
        log('floor extent %.0f top %.1f' % (e.x, o.z + e.z))
    elif isinstance(a, unreal.PlayerStart):
        # The start of the long bridge.
        a.set_actor_location(V(0, 5350, 225), False, False)
        a.set_actor_rotation(unreal.Rotator(0, 0, -90), False)

fogs = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.ExponentialHeightFog)]
fog = fogs[0] if fogs else eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, 0))
fog.set_actor_location(V(0, 0, 0), False, False)
fog_component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
fog_component.set_editor_property('fog_density', 0.03)
fog_component.set_editor_property('fog_height_falloff', 0.4)
fog_component.set_editor_property('fog_inscattering_luminance', unreal.LinearColor(0.8, 0.86, 0.9, 1))
log('height fog %s' % ('reused' if fogs else 'added'))

disc('Hub_中央台地', HUB_RADIUS, HUB_TOP, HUB_TOP + 100)
tower((0, 0, HUB_TOP))

# West: turned so the entrance bridge faces the tower.
wind = place_court(wind_data, 90.0, (-5805.0, 145.0, 650.0), 'FengLingYuan')
wire_wind(wind)
# North: the south wing already faces the tower.
wood = place_court(wood_data, 0.0, (0.0, -6000.0, 322.0), 'LuoYeYuan')
r = wire_wood(wood)
spawn_wood_props(wood)
wood.attach_all_to(r)
# East: turned so the entrance bridge faces the tower.
water = place_court(water_data, -90.0, (5333.0, -42.0, 22.0), 'JingShuiYuan')
wire_water(water)

RING = {
    'S': (0, 3000, 120), 'SW': (-2300, 2200, 380), 'W': (-3000, -700, 650), 'NW': (-2300, -2300, 500),
    'N': (0, -3000, 330), 'NE': (2300, -2300, 180), 'E': (3000, 0, 30), 'SE': (2300, 2200, 70),
}


def node(label, at, radius=280.0):
    block(CYLINDER, label, (at[0], at[1], at[2] - 15), (radius / 50, radius / 50, 0.3))


def path(label, points, width=420.0):
    for i in range(len(points) - 1):
        road('%s_%d' % (label, i + 1), points[i], points[i + 1], width)
    for i in range(1, len(points) - 1):
        node('%s_节点%d' % (label, i), points[i], width * 0.5 + 10)


order = ['S', 'SW', 'W', 'NW', 'N', 'NE', 'E', 'SE']
for i, k in enumerate(order):
    road('主路_%s_%s' % (k, order[(i + 1) % 8]), RING[k], RING[order[(i + 1) % 8]])
    node('主路节点_' + k, RING[k])

for k in ('S', 'W', 'N', 'E'):
    x, y, _ = RING[k]
    d = math.hypot(x, y)
    road('上台路_' + k, RING[k], (x / d * (HUB_RADIUS - 20), y / d * (HUB_RADIUS - 20), HUB_TOP))


def on(court, x, y, z):
    q = court.p(x, y, z)
    return (q.x, q.y, q.z)


path('入院路_风铃院', [RING['W'], on(wind, -445, -2200, 5)])
path('入院路_落叶院', [RING['N'], (-950, -3000, 330), (-950, -4300, 328), on(wood, -700, 1570, 3)])
# V0.2 gives 落叶院 a separate route back to the ring; it leaves by the other ramp of the south wing.
path('出院路_落叶院', [on(wood, 640, 1560, 3), (950, -4300, 328), (950, -3000, 300), (950, -2711, 268)])
path('入院路_镜水院', [RING['E'], on(water, -42, -2030, 4)])
# 风铃院 ends on the far side, so a return road leads back to the ring without retracing the court.
path('回程路_风铃院', [on(wind, 320, 1570, 0), (-7450, 2000, 600), RING['SW']])

# Entrance: bridge and placeholder arch from the south.
road('雾桥', (0, 5500, 120), RING['S'], 520.0)
block(CUBE, '雾桥拱门_西', (-335, 4200, 120 + 200), (0.7, 0.8, 4.0))
block(CUBE, '雾桥拱门_东', (335, 4200, 120 + 200), (0.7, 0.8, 4.0))
block(CUBE, '雾桥拱门_顶', (0, 4200, 120 + 435), (7.4, 0.8, 0.7))
# First listening lesson, near the far end of the bridge.
lesson = eas.spawn_actor_from_class(echo_class('EchoTutorialPoint'), V(0, 3300, 200), unreal.Rotator(0, 0, 0))
lesson.set_actor_label('第一次聆听')
lesson.set_folder_path('Echo')

save_level('HuiXiangYuan')

# Layout data for checking the map without opening the editor.
rows = []
for a in eas.get_all_level_actors():
    o, e = a.get_actor_bounds(False)
    if e.x < 20000:
        rows.append('LAYOUT %s|%s|%.0f|%.0f|%.0f|%.0f|%.0f|%.0f' % (str(a.get_folder_path()), a.get_actor_label(), o.x, o.y, e.x, e.y, o.z - e.z, o.z + e.z))
for r in rows:
    log(r)
