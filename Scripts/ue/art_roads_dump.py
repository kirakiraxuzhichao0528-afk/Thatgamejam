# Writes the walkway network as it stands in HuiXiangYuan to Scripts/three/data/roads.json, for Scripts/three/props.js to
# build the stone paths from. Reads the walkway boxes and junction discs that build_garden.py placed (and art moved),
# so it must run before art_props.py replaces them. Read only for the level.
# Run: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/art_roads_dump.py -unattended -nop4 -nosplash
import json
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'three', 'data', 'roads.json')
SEGMENT_PREFIXES = ('主路_', '上台路_', '入院路_', '出院路_', '回程路_', '雾桥')
NODE_MARK = '节点'


def log(s):
    unreal.log('TWR ' + s)


def vec(v):
    return [round(v.x, 1), round(v.y, 1), round(v.z, 1)]


unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/LEVEL/HuiXiangYuan')
segments, nodes, hub = [], [], None
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    label = a.get_actor_label()
    if a.get_class().get_name() != 'StaticMeshActor':
        continue
    loc, s = a.get_actor_location(), a.get_actor_scale3d()
    if label == 'Hub_中央台地':
        hub = {'at': vec(loc), 'radius': round(s.x * 50, 1), 'top': round(loc.z + s.z * 50, 1)}
    elif NODE_MARK in label:
        nodes.append({'label': label, 'at': [round(loc.x, 1), round(loc.y, 1), round(loc.z + s.z * 50, 1)], 'radius': round(s.x * 50, 1), 'ring': label.startswith('主路节点_')})
    elif label.startswith(SEGMENT_PREFIXES) and not label.startswith('雾桥拱门') and label != '雾桥_拱桥':
        # A unit cube stretched along its X axis; its top face runs between the two ends.
        f, u = a.get_actor_forward_vector(), a.get_actor_up_vector()
        half, lift = s.x * 50, s.z * 50
        ends = [[loc.x + f.x * k * half + u.x * lift, loc.y + f.y * k * half + u.y * lift, loc.z + f.z * k * half + u.z * lift] for k in (1, -1)]
        segments.append({'label': label, 'a': [round(c, 1) for c in ends[0]], 'b': [round(c, 1) for c in ends[1]], 'width': round(s.y * 100, 1)})
if not segments:
    # art_props.py has already replaced the walkway boxes with stone paths; roads.json stays the record of the network.
    log('no walkway boxes left in the level; roads.json kept as it is')
    raise SystemExit(0)
data = {'segments': sorted(segments, key=lambda x: x['label']), 'nodes': sorted(nodes, key=lambda x: x['label']), 'hub': hub}
json.dump(data, open(OUT, 'w', encoding='utf-8'), ensure_ascii=False, indent=1)
log('roads dumped: %d segments, %d nodes (%d ring), hub %s' % (len(segments), len(nodes), sum(n['ring'] for n in nodes), hub))
