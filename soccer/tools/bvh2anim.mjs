// Converts CMU Graphics Lab motion-capture BVH files into a compact animation
// pack for the game: canonical skeleton (meters) + clips as per-bone quaternions
// at 30 fps. Loop clips are cut to one clean gait cycle and made in-place;
// one-shot clips (kicks, jumps) keep root motion and carry event times.
//
// Usage: node tools/bvh2anim.mjs <cmu-data-dir> [out.json]
import fs from 'node:fs';
import path from 'node:path';
import * as THREE from 'three';

const DATA = process.argv[2];
const OUT = process.argv[3] || 'assets/anim.json';
if (!DATA) { console.error('usage: bvh2anim <cmu data dir> [out]'); process.exit(1); }

const FPS = 30;
const HIP_H = 0.97; // target standing hip height in meters
const DROP = new Set(['LeftFingerBase', 'LeftHandIndex1', 'LThumb', 'RightFingerBase', 'RightHandIndex1', 'RThumb']);

// ---------------------------------------------------------------- parsing
function parseBVH(text) {
  const tok = text.split(/\s+/).filter(Boolean);
  let i = 0;
  const joints = [];
  const stack = [];
  let chan = 0;
  while (tok[i] !== 'MOTION') {
    const t = tok[i++];
    if (t === 'ROOT' || t === 'JOINT') {
      const j = { name: tok[i++], parent: stack.length ? stack[stack.length - 1] : -1, offset: null, channels: [], chOff: 0 };
      joints.push(j); stack.push(joints.length - 1);
    } else if (t === 'End') { i++; // Site
      // skip End Site block
      let depth = 0; do { const u = tok[i++]; if (u === '{') depth++; else if (u === '}') depth--; } while (depth > 0);
    } else if (t === 'OFFSET') {
      joints[stack[stack.length - 1]].offset = [+tok[i++], +tok[i++], +tok[i++]];
    } else if (t === 'CHANNELS') {
      const n = +tok[i++]; const j = joints[stack[stack.length - 1]]; j.chOff = chan;
      for (let k = 0; k < n; k++) j.channels.push(tok[i++]); chan += n;
    } else if (t === '}') stack.pop();
  }
  i++; // MOTION
  i++; const nFrames = +tok[i++]; // Frames:
  i += 2; const dt = +tok[i++]; // Frame Time:
  const frames = [];
  for (let f = 0; f < nFrames; f++) { const a = new Float32Array(chan); for (let c = 0; c < chan; c++) a[c] = +tok[i++]; frames.push(a); }
  return { joints, frames, dt };
}

const AX = { Xrotation: new THREE.Vector3(1, 0, 0), Yrotation: new THREE.Vector3(0, 1, 0), Zrotation: new THREE.Vector3(0, 0, 1) };
const _q = new THREE.Quaternion();
function localPose(bvh, frame) {
  // returns {pos: Vector3 (root), rot: Quaternion[] per joint}
  const rot = []; let pos = new THREE.Vector3();
  for (const j of bvh.joints) {
    const q = new THREE.Quaternion();
    j.channels.forEach((c, k) => {
      const v = frame[j.chOff + k];
      if (c.endsWith('position')) pos.setComponent('XYZ'.indexOf(c[0]), v);
      else q.multiply(_q.setFromAxisAngle(AX[c], v * Math.PI / 180));
    });
    rot.push(q);
  }
  return { pos, rot };
}
function fk(bvh, pose, scale) {
  const n = bvh.joints.length, gq = [], gp = [];
  for (let k = 0; k < n; k++) {
    const j = bvh.joints[k];
    const off = new THREE.Vector3(...j.offset).multiplyScalar(scale);
    if (j.parent < 0) { gq[k] = pose.rot[k].clone(); gp[k] = pose.pos.clone().multiplyScalar(scale).add(off); }
    else { gq[k] = gq[j.parent].clone().multiply(pose.rot[k]); gp[k] = off.applyQuaternion(gq[j.parent]).add(gp[j.parent]); }
  }
  return { gq, gp };
}
// standing hip height from rest offsets (left leg chain)
function restHipHeight(bvh) {
  const idx = n => bvh.joints.findIndex(j => j.name === n);
  let h = 0; for (const n of ['LeftUpLeg', 'LeftLeg', 'LeftFoot']) h += -bvh.joints[idx(n)].offset[1];
  return h + 0.9; // ankle height above ground (approx, source units)
}
function resample(bvh) {
  const src = bvh.frames, dt = bvh.dt, dur = (src.length - 1) * dt, n = Math.floor(dur * FPS) + 1, out = [];
  for (let f = 0; f < n; f++) {
    const t = f / FPS / dt, a = Math.floor(t), b = Math.min(src.length - 1, a + 1), u = t - a;
    const pa = localPose(bvh, src[a]), pb = localPose(bvh, src[b]);
    out.push({ pos: pa.pos.lerp(pb.pos, u), rot: pa.rot.map((q, k) => q.slerp(pb.rot[k], u)) });
  }
  return out;
}
const yawOf = q => { const v = new THREE.Vector3(0, 0, 1).applyQuaternion(q); return Math.atan2(v.x, v.z); };
const yawQ = a => new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), a);
function unwrap(a) { for (let i = 1; i < a.length; i++) { while (a[i] - a[i - 1] > Math.PI) a[i] -= 2 * Math.PI; while (a[i] - a[i - 1] < -Math.PI) a[i] += 2 * Math.PI; } return a; }

// ---------------------------------------------------------------- load all
const cache = new Map();
function load(id) {
  if (cache.has(id)) return cache.get(id);
  const [subj] = id.split('_');
  const file = path.join(DATA, subj.padStart(3, '0'), id + '.bvh');
  const bvh = parseBVH(fs.readFileSync(file, 'utf8'));
  bvh.scale = HIP_H / restHipHeight(bvh);
  bvh.poses = resample(bvh);
  cache.set(id, bvh); return bvh;
}

// canonical skeleton from subject 16
const canon = load('16_35');
const keep = canon.joints.map((j, k) => DROP.has(j.name) ? -1 : k).filter(k => k >= 0);
const keepNames = keep.map(k => canon.joints[k].name);
const skeleton = {
  names: keepNames,
  parents: keep.map(k => { const p = canon.joints[k].parent; return p < 0 ? -1 : keep.indexOf(p); }),
  offsets: keep.map(k => canon.joints[k].offset.map(v => +(v * canon.scale).toFixed(4))),
};

function mapRot(bvh, pose) { // per canonical joint (by name)
  return keepNames.map(n => { const k = bvh.joints.findIndex(j => j.name === n); return k < 0 ? new THREE.Quaternion() : pose.rot[k]; });
}
const LIMBS = ['LeftUpLeg', 'LeftLeg', 'RightUpLeg', 'RightLeg', 'LeftArm', 'LeftForeArm', 'RightArm', 'RightForeArm', 'Spine', 'LeftFoot', 'RightFoot'];
function poseDist(bvh, a, b) {
  let d = 0;
  for (const n of LIMBS) { const k = bvh.joints.findIndex(j => j.name === n); d += 1 - Math.abs(bvh.poses[a].rot[k].dot(bvh.poses[b].rot[k])); }
  d += 4 * Math.abs(bvh.poses[a].pos.y - bvh.poses[b].pos.y) * bvh.scale;
  return d;
}

// ---------------------------------------------------------------- clip builders
function encode(rots, rootY, extra = {}) {
  const q = [];
  for (const fr of rots) for (const r of fr) q.push(+r.x.toFixed(4), +r.y.toFixed(4), +r.z.toFixed(4), +r.w.toFixed(4));
  return { fps: FPS, frames: rots.length, q, rootY: rootY.map(v => +v.toFixed(4)), ...extra };
}

function loopClip(id, { from = 0.15, to = 1e9, min = 0.45, max = 1.4, fade = 4 } = {}) {
  const bvh = load(id), P = bvh.poses, N = P.length;
  const f0 = Math.max(2, Math.round(from * FPS)), f1 = Math.min(N - 1, Math.round(to * FPS));
  let best = null;
  for (let i = f0; i < f1; i++) for (let j = i + Math.round(min * FPS); j <= Math.min(f1, i + Math.round(max * FPS)); j++) {
    const d = poseDist(bvh, i, j) / Math.sqrt(j - i); if (!best || d < best.d) best = { i, j, d };
  }
  const { i, j } = best, len = j - i;
  // heading: hips yaw per frame, linear drift removed, average to +Z
  const yaws = unwrap(P.slice(i, j + 1).map(p => yawOf(p.rot[0])));
  const drift = (yaws[len] - yaws[0]);
  const avg = yaws.reduce((s, v, k) => s + (v - drift * k / len), 0) / (len + 1);
  const rots = [], rootY = [];
  const disp = new THREE.Vector3();
  for (let k = 0; k < len; k++) {
    const p = P[i + k], corr = yawQ(-(avg + drift * k / len));
    const r = mapRot(bvh, p).map(q => q.clone()); r[0] = corr.clone().multiply(r[0]);
    rots.push(r); rootY.push(p.pos.y * bvh.scale);
  }
  disp.copy(P[j].pos).sub(P[i].pos).multiplyScalar(bvh.scale).applyQuaternion(yawQ(-avg)); disp.y = 0;
  // cross-fade the seam
  for (let k = 0; k < fade; k++) {
    const u = (k + 1) / (fade + 1), a = len - fade + k;
    rots[a] = rots[a].map((q, b) => q.clone().slerp(rots[0][b], u * 0.5)); // ease the seam toward the first frame
  }
  // phase-align: frame 0 = left foot furthest forward (heel strike), so all
  // locomotion cycles share the same phase convention and blend cleanly
  const lt = bvh.joints.findIndex(q => q.name === 'LeftFoot'), rt = bvh.joints.findIndex(q => q.name === 'RightFoot');
  let sh = 0, bestF = -1e9;
  for (let k = 0; k < len; k++) {
    const g = fk(bvh, P[i + k], bvh.scale), corr = yawQ(-(avg + drift * k / len));
    const dz = g.gp[lt].clone().sub(g.gp[rt]).applyQuaternion(corr).z;
    if (dz > bestF) { bestF = dz; sh = k; }
  }
  rots.push(...rots.splice(0, sh)); rootY.push(...rootY.splice(0, sh));
  const dur = len / FPS;
  const speed = disp.length() / dur;
  const vdir = disp.clone().normalize();
  console.log(`loop ${id}: shift ${sh} frames ${i}-${j} (${dur.toFixed(2)}s) dist ${best.d.toFixed(3)} speed ${speed.toFixed(2)} m/s dir ${vdir.x.toFixed(2)},${vdir.z.toFixed(2)}`);
  return encode(rots, rootY, { loop: true, speed: +speed.toFixed(3), dir: [+vdir.x.toFixed(3), +vdir.z.toFixed(3)] });
}

function idleClip(id, secs = 3) {
  const bvh = load(id), P = bvh.poses, N = P.length, L = Math.round(secs * FPS);
  // calmest window: least root travel + least limb change
  let best = null;
  for (let s = 30; s + L < N; s += 10) {
    let e = P[s + L].pos.distanceTo(P[s].pos);
    for (let k = s; k < s + L; k += 3) e += poseDist(bvh, k, k + 3) * 3;
    e += poseDist(bvh, s, s + L) * 20;
    if (!best || e < best.e) best = { s, e };
  }
  const yaw = yawOf(P[best.s].rot[0]);
  const rots = [], rootY = [];
  for (let k = 0; k < L; k++) { const p = P[best.s + k]; const r = mapRot(bvh, p).map(q => q.clone()); r[0] = yawQ(-yaw).multiply(r[0]); rots.push(r); rootY.push(p.pos.y * bvh.scale); }
  const fade = 12; for (let k = 0; k < fade; k++) { const a = L - fade + k, u = (k + 1) / (fade + 1); rots[a] = rots[a].map((q, b) => q.clone().slerp(rots[0][b], u)); rootY[a] = rootY[a] * (1 - u) + rootY[0] * u; }
  console.log(`idle ${id}: start ${best.s} len ${L}`);
  return encode(rots, rootY, { loop: true, speed: 0, dir: [0, 1] });
}

function kickClip(id, { pre = 0.8, post = 0.75 } = {}) {
  const bvh = load(id), P = bvh.poses, N = P.length;
  const ti = n => bvh.joints.findIndex(j => j.name === n);
  const glob = P.map(p => fk(bvh, p, bvh.scale));
  let best = { v: 0 };
  for (const [foot, nm] of [['R', 'RightToeBase'], ['L', 'LeftToeBase']]) {
    const k = ti(nm);
    for (let f = 6; f < N - 1; f++) { const v = glob[f + 1].gp[k].distanceTo(glob[f - 1].gp[k]) * FPS / 2; if (v > best.v) best = { v, f, foot, k }; }
  }
  const c = best.f, s = Math.max(3, c - Math.round(pre * FPS)), e = Math.min(N - 1, c + Math.round(post * FPS));
  // face the strike direction: horizontal toe velocity at contact
  const sv = glob[c + 1].gp[best.k].clone().sub(glob[c - 1].gp[best.k]);
  const yaw = Math.atan2(sv.x, sv.z), corr = yawQ(-yaw);
  const base = P[c].pos.clone();
  const rots = [], rootY = [], rootXZ = [];
  for (let f = s; f <= e; f++) {
    const p = P[f]; const r = mapRot(bvh, p).map(q => q.clone()); r[0] = corr.clone().multiply(r[0]);
    rots.push(r); rootY.push(p.pos.y * bvh.scale);
    const d = p.pos.clone().sub(base).multiplyScalar(bvh.scale).applyQuaternion(corr); rootXZ.push(+d.x.toFixed(3), +d.z.toFixed(3));
  }
  // where the kicking foot is at contact, relative to the root (in clip space)
  const footRel = glob[c].gp[best.k].clone().sub(glob[c].gp[0]).applyQuaternion(corr);
  console.log(`kick ${id}: contact f${c} foot ${best.foot} speed ${best.v.toFixed(1)} m/s window ${s}-${e} footRel ${footRel.x.toFixed(2)},${footRel.z.toFixed(2)}`);
  return encode(rots, rootY, { loop: false, rootXZ, hit: +((c - s) / FPS).toFixed(3), foot: best.foot, footRel: [+footRel.x.toFixed(3), +footRel.z.toFixed(3)] });
}

function oneShot(id, from, to) {
  const bvh = load(id), P = bvh.poses;
  const s = Math.round(from * FPS), e = Math.min(P.length - 1, Math.round(to * FPS));
  const yaw = yawOf(P[s].rot[0]), corr = yawQ(-yaw), base = P[s].pos.clone();
  const rots = [], rootY = [], rootXZ = [];
  for (let f = s; f <= e; f++) { const p = P[f]; const r = mapRot(bvh, p).map(q => q.clone()); r[0] = corr.clone().multiply(r[0]); rots.push(r); rootY.push(p.pos.y * bvh.scale);
    const d = p.pos.clone().sub(base).multiplyScalar(bvh.scale).applyQuaternion(corr); rootXZ.push(+d.x.toFixed(3), +d.z.toFixed(3)); }
  console.log(`oneshot ${id}: ${s}-${e}`);
  return encode(rots, rootY, { loop: false, rootXZ });
}

// ---------------------------------------------------------------- build
const clips = {
  idle: idleClip('40_10', 3.2),
  walk: loopClip('16_15', { from: 0.5, min: 0.8, max: 1.4 }),
  jog: loopClip('35_17', { from: 0.3, min: 0.5, max: 1.0 }),
  run: loopClip('16_35', { from: 0.25, min: 0.45, max: 0.9 }),
  sprint: loopClip('09_01', { from: 0.2, min: 0.4, max: 0.8 }),
  kick1: kickClip('10_01'),
  kick2: kickClip('10_02'),
  kick3: kickClip('10_03'),
  kick5: kickClip('10_05'),
  kick6: kickClip('10_06'),
  kick11: kickClip('11_01'),
  jump: oneShot('13_11', 0.4, 2.6),
};
const out = { source: 'CMU Graphics Lab Motion Capture Database (mocap.cs.cmu.edu), BVH conversion by B. Hahne', skeleton, clips };
fs.mkdirSync(path.dirname(OUT), { recursive: true });
fs.writeFileSync(OUT, JSON.stringify(out));
console.log(`wrote ${OUT} ${(fs.statSync(OUT).size / 1024).toFixed(0)} KB, ${keepNames.length} joints`);
