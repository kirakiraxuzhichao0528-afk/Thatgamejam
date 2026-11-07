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
  for (const arr of [p, n]) {
    for (let i = 0; i < arr.length; i += 9) {
      for (let k = 0; k < 3; k++) {
        const t = arr[i + 3 + k];
        arr[i + 3 + k] = arr[i + 6 + k];
        arr[i + 6 + k] = t;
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
