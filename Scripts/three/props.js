// 回响园 props made in code: delivery slots, resonance pillars, the water curtain, the first-listening chime,
// echoes and their ripple, diverter marks, the bridge gate, the water court landing and the long bridge.
// The style sample renders them; with ?export it posts each one for Scripts/ue/art_props.py to build in UE.
// Units are centimetres in three.js axes (Y up). UE axes are (x, z, y) of these, with the triangle order reversed.
import * as THREE from 'three';
import { mergeGeometries } from './vendor/jsm/utils/BufferGeometryUtils.js';

const PI = Math.PI;

// ---------------------------------------------------------------- Pieces and parts
/** Keeps position and normal only, without an index, so pieces of any kind merge. */
function clean(g) {
  if (!g.attributes.normal) g.computeVertexNormals();
  for (const name of Object.keys(g.attributes)) if (name !== 'position' && name !== 'normal') g.deleteAttribute(name);
  const out = g.index ? g.toNonIndexed() : g;
  fixWinding(out);
  return out;
}

/** Turns triangles so their winding agrees with their normals; UE draws one side only. */
function fixWinding(g) {
  const p = g.attributes.position.array, n = g.attributes.normal.array;
  let agree = 0;
  for (let i = 0; i < p.length; i += 9) {
    const ax = p[i + 3] - p[i], ay = p[i + 4] - p[i + 1], az = p[i + 5] - p[i + 2];
    const bx = p[i + 6] - p[i], by = p[i + 7] - p[i + 1], bz = p[i + 8] - p[i + 2];
    const cx = ay * bz - az * by, cy = az * bx - ax * bz, cz = ax * by - ay * bx;
    const dot = cx * (n[i] + n[i + 3] + n[i + 6]) + cy * (n[i + 1] + n[i + 4] + n[i + 7]) + cz * (n[i + 2] + n[i + 5] + n[i + 8]);
    agree += dot >= 0 ? 1 : -1;
  }
  if (agree >= 0) return;
  // Swap the second and third corner of every triangle in every attribute, so per-vertex data stays with its vertex.
  for (const attr of Object.values(g.attributes)) {
    const arr = attr.array, k = attr.itemSize;
    for (let i = 0; i < arr.length; i += 3 * k) {
      for (let c = 0; c < k; c++) {
        const t = arr[i + k + c];
        arr[i + k + c] = arr[i + 2 * k + c];
        arr[i + 2 * k + c] = t;
      }
    }
  }
}

/** Lathe from a profile of [radius, height] pairs, with normals turned to face away from the axis. */
function lathe(profile, segments = 48) {
  const g = new THREE.LatheGeometry(profile.map(([r, y]) => new THREE.Vector2(r, y)), segments);
  g.computeVertexNormals();
  const p = g.attributes.position, n = g.attributes.normal;
  let out = 0;
  for (let i = 0; i < p.count; i++) out += p.getX(i) * n.getX(i) + p.getZ(i) * n.getZ(i);
  if (out < 0) {
    for (let i = 0; i < n.count; i++) n.setXYZ(i, -n.getX(i), -n.getY(i), -n.getZ(i));
  }
  return g;
}

const at = (g, x = 0, y = 0, z = 0) => g.translate(x, y, z);

/** One material slot: merged pieces with a 0..1 gradient along y (height), x, z or r (outward from the axis). */
function part(key, pieces, mode = 'y') {
  const g = mergeGeometries(pieces.map(clean));
  g.computeBoundingBox();
  const b = g.boundingBox, p = g.attributes.position, t = new Float32Array(p.count);
  const axis = { x: 0, y: 1, z: 2 }[mode];
  let maxR = 1e-6;
  if (mode === 'r') for (let i = 0; i < p.count; i++) maxR = Math.max(maxR, Math.hypot(p.getX(i), p.getZ(i)));
  for (let i = 0; i < p.count; i++) {
    if (mode === 'r') t[i] = Math.hypot(p.getX(i), p.getZ(i)) / maxR;
    else {
      const lo = b.min.getComponent(axis), hi = b.max.getComponent(axis);
      t[i] = (p.getComponent(i, axis) - lo) / Math.max(hi - lo, 1e-6);
    }
  }
  g.setAttribute('aGrad', new THREE.BufferAttribute(t, 1));
  return { key, geo: g };
}

// ---------------------------------------------------------------- Line icons, shared with the UI symbols
/** Samples an absolute SVG path (M L H V C A Z) into polylines in SVG units. */
function svgPolylines(d) {
  const tokens = d.match(/[MLHVCAZ]|-?\d*\.?\d+/gi);
  const lines = [];
  let cur = null, x = 0, y = 0, sx = 0, sy = 0, cmd = '', i = 0;
  const num = () => parseFloat(tokens[i++]);
  while (i < tokens.length) {
    if (/[A-Z]/i.test(tokens[i])) cmd = tokens[i++].toUpperCase();
    if (cmd === 'M') { x = num(); y = num(); sx = x; sy = y; cur = [[x, y]]; lines.push(cur); cmd = 'L'; continue; }
    if (cmd === 'Z') { cur.push([sx, sy]); cur.closed = true; x = sx; y = sy; continue; }
    if (cmd === 'L') { x = num(); y = num(); cur.push([x, y]); continue; }
    if (cmd === 'H') { x = num(); cur.push([x, y]); continue; }
    if (cmd === 'V') { y = num(); cur.push([x, y]); continue; }
    if (cmd === 'C') {
      const x1 = num(), y1 = num(), x2 = num(), y2 = num(), x3 = num(), y3 = num();
      for (let s = 1; s <= 16; s++) {
        const t = s / 16, u = 1 - t;
        cur.push([u * u * u * x + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3, u * u * u * y + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3]);
      }
      x = x3; y = y3;
      continue;
    }
    if (cmd === 'A') {
      // SVG arc to centre form (SVG 1.1, F.6.5), circles only.
      const r0 = num(); num(); num(); const large = num(), sweep = num(), x2 = num(), y2 = num();
      const dx = (x - x2) / 2, dy = (y - y2) / 2;
      const r = Math.max(r0, Math.hypot(dx, dy));
      const k = (large === sweep ? -1 : 1) * Math.sqrt(Math.max(r * r - dx * dx - dy * dy, 0) / (dx * dx + dy * dy));
      const cx = k * dy + (x + x2) / 2, cy = -k * dx + (y + y2) / 2;
      const a0 = Math.atan2(y - cy, x - cx);
      let span = Math.atan2(y2 - cy, x2 - cx) - a0;
      if (sweep && span < 0) span += 2 * PI;
      if (!sweep && span > 0) span -= 2 * PI;
      for (let s = 1; s <= 20; s++) cur.push([cx + r * Math.cos(a0 + span * s / 20), cy + r * Math.sin(a0 + span * s / 20)]);
      x = x2; y = y2;
      continue;
    }
    i++;
  }
  return lines;
}

/** A stroked icon as round tubes, centred on the origin in the XY plane. size is the 48-unit box in centimetres. */
function iconTubes(paths, size, radius) {
  const s = size / 48, pieces = [];
  for (const d of paths) {
    for (const line of svgPolylines(d)) {
      const pts = line.map(([x, y]) => new THREE.Vector3((x - 24) * s, (24 - y) * s, 0));
      const unique = pts.filter((p, i) => i === 0 || p.distanceTo(pts[i - 1]) > 0.05);
      if (unique.length < 2) continue;
      const closed = !!line.closed && unique.length > 3;
      if (closed) unique.pop();
      const curve = new THREE.CatmullRomCurve3(unique, closed, 'centripetal');
      pieces.push(new THREE.TubeGeometry(curve, Math.max(unique.length * 3, 24), radius, 8, closed));
      if (!closed) {
        pieces.push(at(new THREE.SphereGeometry(radius, 10, 8), unique[0].x, unique[0].y, 0));
        const e = unique[unique.length - 1];
        pieces.push(at(new THREE.SphereGeometry(radius, 10, 8), e.x, e.y, 0));
      }
    }
  }
  return pieces;
}

export const ICONS = {
  wind: ['M5 18H28A6 6 0 1 0 22 12', 'M5 27H36A5.5 5.5 0 1 1 30.5 32.5', 'M5 36H17A3.5 3.5 0 1 1 13.5 39.5'],
  wood: ['M24 5C11 14 9 31 24 43C39 31 37 14 24 5Z', 'M24 15V43', 'M24 25L31 18.5', 'M24 33L16.5 26.5'],
  water: ['M24 5C17 15 12 21 12 28.5A12 12 0 0 0 36 28.5C36 21 31 15 24 5Z', 'M18 30A6 6 0 0 0 24 36'],
};

// ---------------------------------------------------------------- The props
// Each returns its parts in its own frame. Comments give the frame's origin and which way is the front.

/** Delivery slot, origin on the ground at its centre, front towards +z (away from the tower). About 150 cm across, 90 cm tall. */
function slot(voice) {
  const stone = [
    lathe([[0, 0], [74, 0], [74, 5], [70, 8], [0, 8]]),
    lathe([[0, 8], [44, 8], [40, 14], [36, 22], [33, 48], [36, 56], [46, 62], [53, 68], [56, 74], [54, 78], [48, 76], [40, 71], [28, 68], [0, 67]]),
  ];
  // A tablet behind the cup carries the voice's symbol, so the slot reads from the path in front.
  // Its symbol sits above the cup's rim so it shows over the cup from the front.
  const tablet = new THREE.Shape();
  tablet.moveTo(-27, 0); tablet.lineTo(27, 0); tablet.lineTo(27, 94); tablet.absarc(0, 94, 27, 0, PI, false); tablet.lineTo(-27, 0);
  const slab = new THREE.ExtrudeGeometry(tablet, { depth: 9, bevelEnabled: true, bevelThickness: 1.5, bevelSize: 1.5, bevelSegments: 2, curveSegments: 24 });
  stone.push(at(slab, 0, 8, -74));
  const key = { wind: 'slotWind', wood: 'slotWood', water: 'slotWater' }[voice];
  const glow = iconTubes(ICONS[voice], 42, 1.8).map(g => at(g, 0, 104, -61.5));
  glow.push(at(new THREE.TorusGeometry(54.5, 2.2, 8, 72).rotateX(PI / 2), 0, 75.5, 0));
  return [part('slotStone', stone), part(key, glow)];
}

/** Resonance pillar, origin on the ground, 500 cm tall, 112 cm across at the foot. */
function pillar() {
  const stone = [lathe([[0, 0], [56, 0], [56, 12], [50, 18], [42, 24], [30, 34], [23, 48], [20, 70], [18, 370], [22, 384], [32, 398], [40, 410], [42, 420], [38, 424], [28, 421], [16, 416], [0, 415]])];
  const glow = [];
  for (const y of [150, 230, 310]) glow.push(at(new THREE.TorusGeometry(20.4, 2.6, 8, 48).rotateX(PI / 2), 0, y, 0));
  glow.push(at(new THREE.OctahedronGeometry(1, 0).scale(16, 34, 16), 0, 462, 0));
  glow.push(at(new THREE.TorusGeometry(30, 1.4, 6, 64).rotateX(PI / 2).rotateZ(0.35), 0, 462, 0));
  return [part('pillarStone', stone), part('pillar', glow)];
}

/** Water curtain, a fluted open tube 1 unit across and tall around its centre; the game stretches it to the barrier. */
function curtain() {
  const g = new THREE.CylinderGeometry(1, 1, 1, 128, 24, true);
  const p = g.attributes.position;
  for (let i = 0; i < p.count; i++) {
    const x = p.getX(i), y = p.getY(i), z = p.getZ(i);
    const a = Math.atan2(z, x);
    const k = 1 + 0.035 * Math.sin(a * 14 + y * 5) + 0.018 * Math.sin(a * 31 - y * 9);
    // The lower edge hangs unevenly, as falling water does.
    const drop = y < -0.49 ? 0.03 * (Math.sin(a * 9) + 1) : 0;
    p.setXYZ(i, x * k, y - drop, z * k);
  }
  g.computeVertexNormals();
  return [part('curtain', [g])];
}

/** The first listening point: a wind chime on a stone post, origin on the ground, arm reaching towards +x. */
function chime() {
  const stone = [
    lathe([[0, 0], [36, 0], [36, 8], [30, 12], [22, 18], [14, 24], [0, 24]], 32),
    at(new THREE.CylinderGeometry(5, 7, 180, 16), 0, 114, 0),
    at(new THREE.SphereGeometry(6.5, 16, 12), 0, 204, 0),
    new THREE.TubeGeometry(new THREE.CatmullRomCurve3([[0, 202, 0], [0, 214, 0], [10, 224, 0], [28, 228, 0], [44, 224, 0]].map(v => new THREE.Vector3(...v))), 32, 3.4, 8, false),
    at(new THREE.SphereGeometry(3.4, 10, 8), 44, 224, 0),
    at(new THREE.CylinderGeometry(0.6, 0.6, 16, 6), 44, 214, 0),
  ];
  const glow = [
    at(lathe([[0, 16], [4, 16], [7, 13.5], [8.5, 8], [9.5, 3], [11.5, 0], [10.5, -0.5], [0, 1.5]], 24), 44, 190, 0),
    at(new THREE.OctahedronGeometry(1, 0).scale(4.5, 9, 4.5), 44, 150, 0),
  ];
  for (const [a, len] of [[0, 24], [2.1, 30], [4.2, 20]]) glow.push(at(new THREE.CylinderGeometry(0.9, 0.9, len, 8), 44 + Math.cos(a) * 5, 189 - len / 2, Math.sin(a) * 5));
  return [part('tutorialStone', stone), part('tutorial', glow)];
}

/** An echo, 100 units across like the engine sphere it replaces; the game scales it down. */
function echoOrb() {
  return [part('ringBase', [
    new THREE.IcosahedronGeometry(26, 3),
    new THREE.TorusGeometry(44, 3.2, 10, 96).rotateX(PI / 2).rotateZ(0.52),
    new THREE.TorusGeometry(44, 3.2, 10, 96).rotateX(PI / 2).rotateZ(-0.52).rotateY(1.05),
  ])];
}

/** The ripple under an echo: a flat ring 100 units across facing up. */
function echoRipple() {
  return [part('ringBase', [new THREE.RingGeometry(40, 50, 96).rotateX(-PI / 2)], 'r')];
}

/** A shallow chevron cut into the ground, origin at its tail, pointing towards +z. */
function diverterMark() {
  const s = new THREE.Shape();
  s.moveTo(0, 60); s.lineTo(36, 24); s.lineTo(36, 8); s.lineTo(0, 42); s.lineTo(-36, 8); s.lineTo(-36, 24); s.lineTo(0, 60);
  const chevron = new THREE.ExtrudeGeometry(s, { depth: 3, bevelEnabled: false }).rotateX(PI / 2).translate(0, 3, 0);
  return [part('diverterMark', [chevron, at(new THREE.CylinderGeometry(7, 7, 3, 20), 0, 1.5, -10), at(new THREE.CylinderGeometry(5, 5, 3, 20), 0, 1.5, -30)], 'z')];
}

/** The gate on the long bridge, origin at the walkway's height at its centre, posts at x ±335, front towards +z.
 *  The posts stand beside the bridge, so they reach 4 m down into the mist like piers. */
function bridgeGate() {
  const posts = [];
  for (const x of [-335, 335]) {
    posts.push(at(new THREE.CylinderGeometry(30, 36, 400, 24), x, -200, 0));
    posts.push(at(new THREE.BoxGeometry(80, 18, 80), x, 9, 0));
    posts.push(at(new THREE.CylinderGeometry(27, 30, 432, 24), x, 234, 0));
    posts.push(at(new THREE.BoxGeometry(76, 16, 76), x, 458, 0));
  }
  const k1 = 16 / (430 * 430), k2 = 26 / (430 * 430), beam = new THREE.Shape();
  beam.moveTo(-430, 500 + k1 * 430 * 430);
  for (let x = -430; x <= 430; x += 20) beam.lineTo(x, 500 + k1 * x * x);
  for (let x = 430; x >= -430; x -= 20) beam.lineTo(x, 544 + k2 * x * x);
  const top = new THREE.ExtrudeGeometry(beam, { depth: 64, bevelEnabled: true, bevelThickness: 2, bevelSize: 2, bevelSegments: 1 }).translate(0, 0, -32);
  return [
    part('arch', posts),
    part('archTop', [top, at(new THREE.BoxGeometry(700, 26, 44), 0, 430, 0), at(new THREE.BoxGeometry(120, 46, 10), 0, 466, 0)], 'x'),
  ];
}

/** The landing at the water court bridge head, origin at the centre of its walking surface, 450 cm in radius. */
function landing() {
  return [
    part('landing', [at(new THREE.CylinderGeometry(450, 450, 4, 96), 0, -2, 0), at(new THREE.TorusGeometry(447, 3, 6, 96).rotateX(PI / 2), 0, -1, 0)], 'r'),
    part('pondRim', [lathe([[450, -3], [446, -12], [440, -60], [0, -60]], 96)]),
  ];
}

// ---------------------------------------------------------------- The long bridge from the art team (qiao.obj)
// 2.6 times matches the walkway's 520 cm width; the sample's LONG_BRIDGE says where it stands.
const BRIDGE = { scale: 2.6 };

/** Reads the bridge model: Maya centimetres, Y up, length along X. Returns its parts with the walking ends at y = 0. */
function bridgeFromObj(text) {
  const v = [], vn = [], tris = [];
  for (const line of text.split('\n')) {
    const t = line.trim().split(/\s+/);
    if (t[0] === 'v') v.push(t.slice(1, 4).map(Number));
    else if (t[0] === 'vn') vn.push(t.slice(1, 4).map(Number));
    else if (t[0] === 'f') {
      const c = t.slice(1).map(s => s.split('/').map(n => parseInt(n, 10) - 1));
      for (let k = 1; k + 1 < c.length; k++) tris.push([c[0], c[k], c[k + 1]]);
    }
  }
  const lo = [0, 1, 2].map(a => Math.min(...v.map(p => p[a]))), hi = [0, 1, 2].map(a => Math.max(...v.map(p => p[a])));
  // The deck is the set of wide upward faces; its top at each point along the length separates rails from deck.
  const bins = 40, deck = new Array(bins).fill(-1e9);
  const binOf = x => Math.min(bins - 1, Math.max(0, Math.floor((x - lo[0]) / (hi[0] - lo[0]) * bins)));
  for (const t of tris) {
    const p = t.map(c => v[c[0]]);
    const zs = p.map(q => q[2]);
    if (Math.max(...zs) - Math.min(...zs) < 150) continue;
    const e1 = [0, 1, 2].map(a => p[1][a] - p[0][a]), e2 = [0, 1, 2].map(a => p[2][a] - p[0][a]);
    const ny = e1[2] * e2[0] - e1[0] * e2[2], len = Math.hypot(e1[1] * e2[2] - e1[2] * e2[1], ny, e1[0] * e2[1] - e1[1] * e2[0]);
    if (Math.abs(ny / len) < 0.5) continue;
    for (const q of p) deck[binOf(q[0])] = Math.max(deck[binOf(q[0])], q[1]);
  }
  for (let i = 0; i < bins; i++) if (deck[i] < -1e8) deck[i] = i > 0 ? deck[i - 1] : deck.find(d => d > -1e8);
  const endTop = deck[0];
  const s = BRIDGE.scale, cx = (lo[0] + hi[0]) / 2, cz = (lo[2] + hi[2]) / 2;
  // Length runs along z in the level (UE y), so the model turns a quarter; the walking ends sit at y = 0.
  const place = q => [(q[2] - cz) * s, (q[1] - endTop) * s, -(q[0] - cx) * s];
  const turnN = n => [n[2], n[1], -n[0]];
  const groups = { bridge: { p: [], n: [] }, bridgeRail: { p: [], n: [] } };
  for (const t of tris) {
    const p = t.map(c => v[c[0]]);
    const edge = p.every(q => q[2] < 246) || p.every(q => q[2] > 412);
    const cy = (p[0][1] + p[1][1] + p[2][1]) / 3, cxm = (p[0][0] + p[1][0] + p[2][0]) / 3;
    const g = edge && cy > deck[binOf(cxm)] + 1 ? groups.bridgeRail : groups.bridge;
    for (const c of t) { g.p.push(...place(v[c[0]])); g.n.push(...turnN(vn[c[2]] ?? [0, 1, 0])); }
  }
  const make = (key, mode) => {
    const geo = new THREE.BufferGeometry();
    geo.setAttribute('position', new THREE.Float32BufferAttribute(groups[key].p, 3));
    geo.setAttribute('normal', new THREE.Float32BufferAttribute(groups[key].n, 3));
    return part(key, [geo], mode);
  };
  return [make('bridge', 'z'), make('bridgeRail', 'y')];
}

// ---------------------------------------------------------------- Stone paths over the mist (data/roads.json)
// The walkway network as it stood in the level (Scripts/ue/art_roads_dump.py), in UE centimetres. Every route keeps its
// points and heights; the paths only change look: one continuous strip per route with rounded corners, a bevelled
// edge and a tapering skirt beneath, and round plazas where routes meet on the ring.
const ROAD = { step: 50, corner: 450, bevel: 6, skirt: 70, skirtIn: 0.8, plazaMin: 330, collideStep: 150, collideDepth: 30 };
const U2T = (x, y, z) => [x, z, y];
const ROUTE_NAMES = [
  ['主路_', 'Ring_'], ['上台路_', 'Ramp_'], ['入院路_风铃院', 'WindIn'], ['入院路_落叶院', 'WoodIn'], ['出院路_落叶院', 'WoodOut'],
  ['入院路_镜水院', 'WaterIn'], ['回程路_风铃院', 'WindBack'], ['雾桥_2', 'WalkSouth'], ['雾桥', 'WalkNorth'],
];

function routeOf(label) {
  for (const [cn, en] of ROUTE_NAMES) {
    if (!label.startsWith(cn)) continue;
    if (en === 'Ring_' || en === 'Ramp_') return en + label.slice(cn.length);
    return en;
  }
  return null;
}

const d2 = (p, q) => Math.hypot(p[0] - q[0], p[1] - q[1]);
const lerp3 = (p, q, t) => [p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t, p[2] + (q[2] - p[2]) * t];

/** Where line p + t*u meets line q + s*v in plan, as t; null when parallel. */
function meet(p, u, q, v) {
  const det = u[0] * v[1] - u[1] * v[0];
  if (Math.abs(det) < 1e-6) return null;
  return ((q[0] - p[0]) * v[1] - (q[1] - p[1]) * v[0]) / det;
}

/** Joins a route's segments end to end into one list of points. */
function chainPoints(segments) {
  const left = segments.map(s => [s.a, s.b]);
  let pts = left.shift();
  while (left.length) {
    const i = left.findIndex(([a, b]) => d2(a, pts[pts.length - 1]) < 20 || d2(b, pts[pts.length - 1]) < 20 || d2(a, pts[0]) < 20 || d2(b, pts[0]) < 20);
    if (i < 0) break;
    const [a, b] = left.splice(i, 1)[0];
    if (d2(a, pts[pts.length - 1]) < 20) pts.push(b);
    else if (d2(b, pts[pts.length - 1]) < 20) pts.push(a);
    else if (d2(b, pts[0]) < 20) pts.unshift(a);
    else pts.unshift(b);
  }
  return pts;
}

/** A centre line through the points with rounded corners, sampled every ROAD.step, each sample [x, y, z, s]. */
function centreLine(pts, easeStart, easeEnd) {
  const out = [];
  const corner = [];
  for (let i = 1; i < pts.length - 1; i++) {
    const a = pts[i - 1], b = pts[i], c = pts[i + 1];
    const u = [b[0] - a[0], b[1] - a[1]], v = [c[0] - b[0], c[1] - b[1]];
    const lu = Math.hypot(...u), lv = Math.hypot(...v);
    const turn = Math.acos(Math.max(-1, Math.min(1, (u[0] * v[0] + u[1] * v[1]) / (lu * lv))));
    const t = turn < 0.05 ? 0 : Math.min(ROAD.corner * Math.tan(turn / 2), lu * 0.45, lv * 0.45);
    corner.push({ t, u: [u[0] / lu, u[1] / lu], v: [v[0] / lv, v[1] / lv] });
  }
  // Plan path: straight runs and quadratic corner curves (close to arcs for these angles).
  const plan = [];
  for (let i = 0; i < pts.length - 1; i++) {
    const a = pts[i], b = pts[i + 1];
    const t0 = i > 0 ? corner[i - 1].t : 0, t1 = i < pts.length - 2 ? corner[i].t : 0;
    const len = d2(a, b), dir = [(b[0] - a[0]) / len, (b[1] - a[1]) / len];
    const from = [a[0] + dir[0] * t0, a[1] + dir[1] * t0], to = [b[0] - dir[0] * t1, b[1] - dir[1] * t1];
    plan.push({ kind: 'line', from, to, za: a[2], zb: b[2], i });
    if (i < pts.length - 2 && t1 > 0) {
      const c = corner[i];
      plan.push({ kind: 'curve', from: to, ctrl: [b[0], b[1]], to: [b[0] + c.v[0] * c.t, b[1] + c.v[1] * c.t], z: b[2] });
    }
  }
  // Heights: straight runs between their points' heights; corners hold the corner height.
  // Runs that start or end on a flat plaza ease in and out so the slope does not kink there.
  const ease = t => t * t * (3 - 2 * t);
  let s = 0;
  for (const [k, piece] of plan.entries()) {
    const n = piece.kind === 'line' ? Math.max(1, Math.ceil(d2(piece.from, piece.to) / ROAD.step)) : 8;
    for (let j = k === 0 ? 0 : 1; j <= n; j++) {
      const t = j / n;
      let x, y, z;
      if (piece.kind === 'line') {
        x = piece.from[0] + (piece.to[0] - piece.from[0]) * t; y = piece.from[1] + (piece.to[1] - piece.from[1]) * t;
        const a = pts[piece.i], b = pts[piece.i + 1], whole = d2(a, b);
        const tt = d2(a, [x, y]) / whole;
        const first = piece.i === 0 && easeStart, last = piece.i === pts.length - 2 && easeEnd;
        const shaped = first && last ? ease(tt) : first ? tt + (ease(tt) - tt) * (1 - tt) : last ? tt + (ease(tt) - tt) * tt : tt;
        z = a[2] + (b[2] - a[2]) * (tt + (shaped - tt) * 0.5);
      } else {
        const u = 1 - t;
        x = u * u * piece.from[0] + 2 * u * t * piece.ctrl[0] + t * t * piece.to[0];
        y = u * u * piece.from[1] + 2 * u * t * piece.ctrl[1] + t * t * piece.to[1];
        z = piece.z;
      }
      if (out.length) s += Math.hypot(x - out[out.length - 1][0], y - out[out.length - 1][1]);
      out.push([x, y, z, s]);
    }
  }
  return out;
}

/** Height of a built route at a plan point, from its nearest centre sample. */
function heightOn(line, p) {
  let best = line[0], bd = Infinity;
  for (const q of line) { const d = d2(q, p); if (d < bd) { bd = d; best = q; } }
  return best[2];
}

/**
 * Builds every path and plaza. Returns { name: { parts, origin, collision, kind } } with geometry in three.js axes
 * relative to origin, origin and collision in UE axes (collision: prisms as 8 points, bottom four then top four).
 */
export function buildRoads(net) {
  const ringNodes = net.nodes.filter(n => n.ring);
  const routes = {};
  for (const s of net.segments) {
    const r = routeOf(s.label);
    if (r) (routes[r] ??= []).push(s);
  }
  const chains = {};
  for (const [name, segs] of Object.entries(routes)) chains[name] = { name, pts: chainPoints(segs), width: Math.max(...segs.map(s => s.width)) };
  const nodeAt = p => ringNodes.find(n => d2(n.at, p) < 20);
  const dirFrom = (n, q) => { const l = d2(n.at, q); return [(q[0] - n.at[0]) / l, (q[1] - n.at[1]) / l]; };

  // A route leaving a ring junction almost along a ring road would lie on top of it; it branches off that road instead,
  // where its next leg's line crosses the ring road.
  const rings = Object.values(chains).filter(c => c.name.startsWith('Ring_'));
  for (const c of Object.values(chains)) {
    if (c.name.startsWith('Ring_') || c.pts.length < 3) continue;
    for (const flip of [false, true]) {
      const pts = flip ? [...c.pts].reverse() : c.pts;
      const n = nodeAt(pts[0]);
      if (!n) continue;
      const d = dirFrom(n, pts[1]);
      for (const r of rings) {
        const other = d2(r.pts[0], n.at) < 20 ? r.pts[1] : d2(r.pts[1], n.at) < 20 ? r.pts[0] : null;
        if (!other) continue;
        const e = dirFrom(n, other);
        if (d[0] * e[0] + d[1] * e[1] < Math.cos(25 * Math.PI / 180)) continue;
        const next = [pts[2][0] - pts[1][0], pts[2][1] - pts[1][1]];
        const t = meet(pts[1], next, n.at, [other[0] - n.at[0], other[1] - n.at[1]]);
        if (t === null) continue;
        const at = [pts[1][0] + next[0] * t, pts[1][1] + next[1] * t, 0];
        pts.splice(0, 2, at);
        c.branchFrom = { ring: r.name, flip };
        if (flip) c.pts = pts.reverse(); else c.pts = pts;
        break;
      }
    }
  }

  // Ends: a plaza, the terrace edge, another path's side, the arched bridge, or a court.
  const hub = net.hub;
  const lines = {};
  function endKind(c, p) {
    if (nodeAt(p)) return { kind: 'plaza', node: nodeAt(p) };
    if (hub && Math.abs(d2(p, hub.at) - hub.radius) < 60 && Math.abs(p[2] - hub.top) < 20) return { kind: 'tuck', len: 40 };
    if (c.name.startsWith('Walk')) return Math.abs(p[1]) > 5400 ? { kind: 'free' } : { kind: 'plain' };
    for (const r of Object.values(chains)) {
      if (r === c || !r.name.startsWith('Ring_')) continue;
      const [a, b] = r.pts;
      const u = [b[0] - a[0], b[1] - a[1]], l2 = u[0] * u[0] + u[1] * u[1];
      const t = ((p[0] - a[0]) * u[0] + (p[1] - a[1]) * u[1]) / l2;
      const off = Math.abs((p[0] - a[0]) * u[1] - (p[1] - a[1]) * u[0]) / Math.sqrt(l2);
      if (t > 0.05 && t < 0.95 && off < 40) return { kind: 'tee', road: r };
    }
    return { kind: 'tuck', len: 60 };
  }

  // Plazas size themselves so no two paths meet outside them.
  const plazaR = {};
  for (const n of ringNodes) {
    const dirs = [];
    let half = 0;
    for (const c of Object.values(chains)) {
      for (const [p, q] of [[c.pts[0], c.pts[1]], [c.pts[c.pts.length - 1], c.pts[c.pts.length - 2]]]) {
        if (d2(p, n.at) < 20) { const d = dirFrom(n, q); dirs.push(Math.atan2(d[1], d[0])); half = Math.max(half, c.width / 2); }
      }
    }
    dirs.sort((a, b) => a - b);
    let gap = Math.PI * 2;
    for (let i = 0; i < dirs.length; i++) gap = Math.min(gap, ((dirs[(i + 1) % dirs.length] - dirs[i]) + Math.PI * 4) % (Math.PI * 2) || Math.PI * 2);
    const reach = half / Math.sin(Math.min(gap, Math.PI * 0.99) / 2);
    plazaR[n.label] = Math.max(ROAD.plazaMin, Math.hypot(reach, half) + 15);
  }

  const out = {};
  // Ring roads first: branching paths read their heights.
  const order = Object.values(chains).sort((a, b) => (a.name.startsWith('Ring_') ? 0 : 1) - (b.name.startsWith('Ring_') ? 0 : 1));
  for (const c of order) {
    const startEnd = endKind(c, c.pts[0]), endEnd = endKind(c, c.pts[c.pts.length - 1]);
    // A path shorter than its plaza's reach is covered by the plaza, which then runs straight to the court.
    const length = c.pts.slice(1).reduce((sum, p, i) => sum + d2(p, c.pts[i]), 0);
    const plazaEnds = [startEnd, endEnd].filter(e => e.kind === 'plaza');
    const intoCourt = [startEnd, endEnd].some(e => e.kind === 'tuck' && e.len === 60);
    if (plazaEnds.length === 1 && intoCourt && length < plazaR[plazaEnds[0].node.label] + 60) continue;
    // A branch point takes the height of the road it leaves. An end at a plaza moves out to the plaza's rim, so the
    // slope arrives level there rather than at the plaza's centre.
    for (const [e, i] of [[startEnd, 0], [endEnd, c.pts.length - 1]]) {
      if (e.kind === 'tee' && lines[e.road.name]) c.pts[i] = [c.pts[i][0], c.pts[i][1], heightOn(lines[e.road.name], c.pts[i])];
      if (e.kind === 'plaza') {
        const R = plazaR[e.node.label], keep = Math.sqrt(Math.max(R * R - (c.width / 2) ** 2, 0));
        const next = c.pts[i === 0 ? 1 : c.pts.length - 2], dir = dirFrom(e.node, next);
        c.pts[i] = [e.node.at[0] + dir[0] * keep, e.node.at[1] + dir[1] * keep, e.node.at[2]];
      }
    }
    const line = centreLine(c.pts, startEnd.kind === 'plaza', endEnd.kind === 'plaza');
    lines[c.name] = line;
    out['SM_ArtRoad_' + c.name] = roadMesh(c, line, startEnd, endEnd, lines, plazaR);
  }
  for (const n of ringNodes) out['SM_ArtPlaza_' + n.label.split('_').pop()] = plazaMesh(n, plazaR[n.label]);
  return out;
}

function topKey(name) {
  return name.startsWith('Ramp_') ? 'rampRoad' : name.startsWith('Walk') ? 'bridge' : 'road';
}

/** One cross-section station: left and right top edge points in UE axes. */
function station(p, tangent, half) {
  const n = [-tangent[1], tangent[0]];
  return { l: [p[0] + n[0] * half, p[1] + n[1] * half, p[2]], r: [p[0] - n[0] * half, p[1] - n[1] * half, p[2]], t: tangent, s: p[3] ?? 0 };
}

function roadMesh(c, line, startEnd, endEnd, lines, plazaR) {
  const half = c.width / 2;
  const tan = i => {
    const a = line[Math.max(i - 1, 0)], b = line[Math.min(i + 1, line.length - 1)];
    const l = Math.hypot(b[0] - a[0], b[1] - a[1]);
    return [(b[0] - a[0]) / l, (b[1] - a[1]) / l];
  };
  let st = line.map((p, i) => station(p, tan(i), half));
  // Trim the ends at plazas so the corners touch the plaza's rim; fit the ends at a branch to the road's edge.
  function fit(stations, e, atStart) {
    const list = atStart ? stations : [...stations].reverse();
    if (e.kind === 'plaza') {
      const R = plazaR[e.node.label], keep = Math.sqrt(Math.max(R * R - half * half, 0));
      while (list.length > 2 && d2(list[1].l.map((v, k) => (v + list[1].r[k]) / 2), e.node.at) < keep) list.shift();
      const first = list[0], mid = first.l.map((v, k) => (v + first.r[k]) / 2);
      const out = atStart ? first.t : first.t.map(v => -v);
      const shift = keep - d2(mid, e.node.at);
      const z = e.node.at[2];
      list[0] = station([mid[0] + out[0] * shift, mid[1] + out[1] * shift, z, first.s], first.t, half);
      // Tucked 30 cm under the plaza.
      list.unshift(station([mid[0] + out[0] * (shift - 30), mid[1] + out[1] * (shift - 30), z - 4, first.s], first.t, half));
    } else if (e.kind === 'tee') {
      const road = lines[e.road.name], [a, b] = e.road.pts;
      const u = [b[0] - a[0], b[1] - a[1]], lu = Math.hypot(...u), un = [u[0] / lu, u[1] / lu];
      const first = list[0], away = atStart ? first.t : first.t.map(v => -v);
      // The near edge of the road being left.
      const side = Math.sign((away[0]) * -un[1] + (away[1]) * un[0]) || 1;
      const edge = [a[0] - un[1] * side * e.road.width / 2, a[1] + un[0] * side * e.road.width / 2];
      const hit = q => { const t = meet(q, first.t, edge, un); return [q[0] + first.t[0] * t, q[1] + first.t[1] * t]; };
      const l = hit(first.l), r = hit(first.r);
      const z = q => heightOn(road, q);
      while (list.length > 2) {
        const m = list[1].l.map((v, k) => (v + list[1].r[k]) / 2);
        const behind = (m[0] - edge[0]) * -un[1] * side + (m[1] - edge[1]) * un[0] * side;
        if (behind > 5) break;
        list.shift();
      }
      list[0] = { l: [l[0], l[1], z(l)], r: [r[0], r[1], z(r)], t: first.t, s: first.s };
      const back = away.map(v => -v * 40);
      list.unshift({ l: [l[0] + back[0], l[1] + back[1], z(l) - 3], r: [r[0] + back[0], r[1] + back[1], z(r) - 3], t: first.t, s: first.s });
    } else if (e.kind === 'tuck') {
      const first = list[0], away = atStart ? first.t.map(v => -v) : first.t;
      const p = first.l.map((v, k) => (v + first.r[k]) / 2);
      list.unshift(station([p[0] + away[0] * e.len, p[1] + away[1] * e.len, p[2] - 3, first.s], first.t, half));
    }
    return atStart ? list : list.reverse();
  }
  st = fit(st, startEnd, true);
  st = fit(st, endEnd, false);
  const total = Math.max(st[st.length - 1].s - st[0].s, 1);

  // Top: three points across so long slabs shade evenly.
  const top = [], topGrad = [], side = [], sideGrad = [];
  const across = s => [s.l, s.l.map((v, k) => (v + s.r[k]) / 2), s.r];
  const ring = s => {
    const n = [s.l[0] - s.r[0], s.l[1] - s.r[1]], ln = Math.hypot(...n) || 1, nx = n[0] / ln, ny = n[1] / ln;
    const mid = s.l.map((v, k) => (v + s.r[k]) / 2), w = Math.hypot(s.l[0] - s.r[0], s.l[1] - s.r[1]) / 2;
    const at = (o, dz) => [mid[0] + nx * o, mid[1] + ny * o, (o > 0 ? s.l[2] : s.r[2]) + dz];
    return [s.l, at(w + 2, -ROAD.bevel), at(w * ROAD.skirtIn, -ROAD.skirt), at(-w * ROAD.skirtIn, -ROAD.skirt), at(-w - 2, -ROAD.bevel), s.r];
  };
  for (const s of st) {
    top.push(across(s)); topGrad.push((s.s - st[0].s) / total);
    side.push(ring(s)); sideGrad.push(1);
  }
  const origin = st[0].l.map((v, k) => Math.round((v + st[0].r[k]) / 2));
  const toT = p => U2T(p[0] - origin[0], p[1] - origin[1], p[2] - origin[2]);
  const grid = (rows, grads, gradMode) => {
    const pos = [], g = [], idx = [];
    const w = rows[0].length;
    rows.forEach((row, i) => row.forEach((p, j) => {
      pos.push(...toT(p));
      g.push(gradMode === 'len' ? grads[i] : j === 0 || j === w - 1 ? 1 : j === 1 || j === w - 2 ? 0.85 : 0);
    }));
    for (let i = 0; i < rows.length - 1; i++) {
      for (let j = 0; j < w - 1; j++) {
        const a = i * w + j, b = a + 1, c2 = a + w, d = c2 + 1;
        idx.push(a, c2, b, b, c2, d);
      }
    }
    const geo = new THREE.BufferGeometry();
    geo.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    geo.setIndex(idx);
    geo.computeVertexNormals();
    return { geo, g };
  };
  const t = grid(top, topGrad, 'len'), sd = grid(side, sideGrad, 'side');
  // The top faces up and the underside faces down; each grid is wound one way throughout, so one vertex decides.
  orient(t.geo, 1, +1);
  orient(sd.geo, 2, -1);
  const parts = [partWithGrad(topKey(c.name), t.geo, t.g), partWithGrad('roadSide', sd.geo, sd.g)];
  // The open end where the walk begins gets a face.
  for (const [e, s] of [[startEnd, st[0]], [endEnd, st[st.length - 1]]]) {
    if (e.kind !== 'free') continue;
    const loop = ring(s).map(toT);
    const pos = [];
    const cx = loop.reduce((a, p) => a + p[0], 0) / loop.length, cy = loop.reduce((a, p) => a + p[1], 0) / loop.length, cz = loop.reduce((a, p) => a + p[2], 0) / loop.length;
    for (let i = 0; i < loop.length; i++) pos.push(cx, cy, cz, ...loop[i], ...loop[(i + 1) % loop.length]);
    const cap = new THREE.BufferGeometry();
    cap.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    cap.computeVertexNormals();
    // Faces away from the path.
    const away = (e === startEnd ? s.t.map(v => -v) : s.t);
    const n = cap.attributes.normal;
    if (n.getX(0) * away[0] + n.getZ(0) * away[1] < 0) for (let i = 0; i < n.count; i++) n.setXYZ(i, -n.getX(i), -n.getY(i), -n.getZ(i));
    parts.push(partWithGrad('roadSide', cap, new Array(cap.attributes.position.count).fill(0.5)));
  }
  // Collision: sloped slabs every ROAD.collideStep along the path.
  const collision = [];
  let last = 0;
  for (let i = 1; i < st.length; i++) {
    if (st[i].s - st[last].s < ROAD.collideStep && i < st.length - 1) continue;
    const a = st[last], b = st[i];
    const rel = p => [p[0] - origin[0], p[1] - origin[1], p[2] - origin[2]];
    const tops = [a.l, b.l, b.r, a.r].map(rel);
    collision.push([...tops.map(p => [p[0], p[1], p[2] - ROAD.collideDepth]), ...tops]);
    last = i;
  }
  return { parts, origin, collision, kind: 'road' };
}

/** Flips every normal when vertex i's normal points against sign (+1 up, -1 down); the winding follows in partWithGrad. */
function orient(geo, i, sign) {
  const n = geo.attributes.normal;
  if (n.getY(i) * sign >= 0) return;
  for (let k = 0; k < n.count; k++) n.setXYZ(k, -n.getX(k), -n.getY(k), -n.getZ(k));
}

/** A part from a grid with its own per-vertex gradient, unrolled and wound to match its normals. */
function partWithGrad(key, geo, grads) {
  geo.setAttribute('aGrad', new THREE.Float32BufferAttribute(grads, 1));
  const g = geo.index ? geo.toNonIndexed() : geo;
  fixWinding(g);
  return { key, geo: g };
}

/** A round plaza at a ring junction, origin at the centre of its walking surface. */
function plazaMesh(n, R) {
  const top = new THREE.CylinderGeometry(R, R, 2, 72, 1, false).translate(0, -1, 0);
  const sideProfile = lathe([[R, 0], [R + 2, -ROAD.bevel], [R * 0.85, -ROAD.skirt - 10], [0, -ROAD.skirt - 10]], 72);
  const collision = [];
  const ringPts = z => Array.from({ length: 16 }, (_, i) => [Math.cos(i / 16 * Math.PI * 2) * R, Math.sin(i / 16 * Math.PI * 2) * R, z]);
  collision.push([...ringPts(-ROAD.collideDepth), ...ringPts(0)]);
  return { parts: [part('roadNode', [top], 'r'), part('roadSide', [sideProfile])], origin: n.at.map(Math.round), collision, kind: 'plaza' };
}

// ---------------------------------------------------------------- Everything, by name
/** Builds every prop. bridgeText is the OBJ file's text. */
export function buildProps(bridgeText) {
  return {
    SM_ArtSlotWind: slot('wind'), SM_ArtSlotWood: slot('wood'), SM_ArtSlotWater: slot('water'),
    SM_ArtPillar: pillar(), SM_ArtCurtain: curtain(), SM_ArtChime: chime(),
    SM_ArtEchoOrb: echoOrb(), SM_ArtEchoRipple: echoRipple(), SM_ArtDiverterMark: diverterMark(),
    SM_ArtBridgeGate: bridgeGate(), SM_ArtLanding: landing(), SM_ArtBridge: bridgeFromObj(bridgeText),
  };
}

/** The data UE needs for one prop: vertices and normals in UE axes, triangles in UE order, a slot per triangle. */
export function exportProp(name, parts, unit = 1) {
  const out = { name, parts: parts.map(p => p.key), verts: [], normals: [], grad: [], tris: [], slots: [] };
  parts.forEach((p, slotIndex) => {
    const pos = p.geo.attributes.position, nor = p.geo.attributes.normal, gr = p.geo.attributes.aGrad;
    const base = out.verts.length / 3;
    for (let i = 0; i < pos.count; i++) {
      out.verts.push(+(pos.getX(i) * unit).toFixed(2), +(pos.getZ(i) * unit).toFixed(2), +(pos.getY(i) * unit).toFixed(2));
      out.normals.push(+nor.getX(i).toFixed(4), +nor.getZ(i).toFixed(4), +nor.getY(i).toFixed(4));
      out.grad.push(+gr.getX(i).toFixed(3));
    }
    for (let i = 0; i < pos.count; i += 3) {
      out.tris.push(base + i, base + i + 2, base + i + 1);
      out.slots.push(slotIndex);
    }
  });
  return out;
}
