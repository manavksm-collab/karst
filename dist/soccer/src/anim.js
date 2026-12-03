// Motion-capture runtime: samples CMU-derived clips, blends poses, mirrors
// left/right, and layers procedural adjustments (lean, look-at, dives).
import * as THREE from 'three';

export class AnimLib {
  constructor(json) {
    const sk = json.skeleton;
    this.names = sk.names; this.parents = sk.parents; this.offsets = sk.offsets;
    this.J = sk.names.length;
    this.index = Object.fromEntries(sk.names.map((n, i) => [n, i]));
    // mirror map: Left* <-> Right*, L* <-> R*
    this.mirrorOf = sk.names.map(n => {
      const m = n.startsWith('Left') ? 'Right' + n.slice(4) : n.startsWith('Right') ? 'Left' + n.slice(5)
        : n[0] === 'L' && n[1] === 'H' ? 'R' + n.slice(1) : n[0] === 'R' && n[1] === 'H' ? 'L' + n.slice(1) : n;
      return this.index[m] ?? this.index[n];
    });
    this.clips = {};
    for (const [name, c] of Object.entries(json.clips)) {
      this.clips[name] = { ...c, name, q: Float32Array.from(c.q), rootY: Float32Array.from(c.rootY),
        rootXZ: c.rootXZ ? Float32Array.from(c.rootXZ) : null, duration: c.frames / c.fps };
    }
  }
  newPose() { return { q: new Float32Array(this.J * 4), y: 0.97, x: 0, z: 0 }; }

  // sample clip at time t (seconds). loop clips wrap; one-shots clamp.
  sample(clip, t, out, mirror = false) {
    const n = clip.frames, f = t * clip.fps;
    let a, b, u;
    if (clip.loop) { const ff = ((f % n) + n) % n; a = Math.floor(ff); b = (a + 1) % n; u = ff - a; }
    else { const ff = Math.max(0, Math.min(n - 1, f)); a = Math.floor(ff); b = Math.min(n - 1, a + 1); u = ff - a; }
    const J = this.J, q = clip.q, o = out.q;
    for (let j = 0; j < J; j++) {
      const src = mirror ? this.mirrorOf[j] : j;
      const ia = (a * J + src) * 4, ib = (b * J + src) * 4;
      let bx = q[ib], by = q[ib + 1], bz = q[ib + 2], bw = q[ib + 3];
      if (q[ia] * bx + q[ia + 1] * by + q[ia + 2] * bz + q[ia + 3] * bw < 0) { bx = -bx; by = -by; bz = -bz; bw = -bw; }
      let x = q[ia] + (bx - q[ia]) * u, y = q[ia + 1] + (by - q[ia + 1]) * u, z = q[ia + 2] + (bz - q[ia + 2]) * u, w = q[ia + 3] + (bw - q[ia + 3]) * u;
      if (mirror) { y = -y; z = -z; }
      const l = Math.hypot(x, y, z, w) || 1;
      o[j * 4] = x / l; o[j * 4 + 1] = y / l; o[j * 4 + 2] = z / l; o[j * 4 + 3] = w / l;
    }
    out.y = clip.rootY[a] + (clip.rootY[b] - clip.rootY[a]) * u;
    if (clip.rootXZ) {
      const r = clip.rootXZ; out.x = (r[a * 2] + (r[b * 2] - r[a * 2]) * u) * (mirror ? -1 : 1); out.z = r[a * 2 + 1] + (r[b * 2 + 1] - r[a * 2 + 1]) * u;
    } else { out.x = 0; out.z = 0; }
    return out;
  }
}

// out = nlerp(a, b, w)
export function blendPose(a, b, w, out) {
  const A = a.q, B = b.q, O = out.q, n = A.length;
  for (let i = 0; i < n; i += 4) {
    let bx = B[i], by = B[i + 1], bz = B[i + 2], bw = B[i + 3];
    if (A[i] * bx + A[i + 1] * by + A[i + 2] * bz + A[i + 3] * bw < 0) { bx = -bx; by = -by; bz = -bz; bw = -bw; }
    const x = A[i] + (bx - A[i]) * w, y = A[i + 1] + (by - A[i + 1]) * w, z = A[i + 2] + (bz - A[i + 2]) * w, ww = A[i + 3] + (bw - A[i + 3]) * w;
    const l = Math.hypot(x, y, z, ww) || 1; O[i] = x / l; O[i + 1] = y / l; O[i + 2] = z / l; O[i + 3] = ww / l;
  }
  out.y = a.y + (b.y - a.y) * w; out.x = a.x + (b.x - a.x) * w; out.z = a.z + (b.z - a.z) * w;
  return out;
}
export function copyPose(src, dst) { dst.q.set(src.q); dst.y = src.y; dst.x = src.x; dst.z = src.z; return dst; }

const _qa = new THREE.Quaternion(), _qb = new THREE.Quaternion();
// pre-multiply a joint's local rotation by an extra rotation (axis-angle in parent space)
export function addRot(pose, j, axis, angle) {
  if (!angle) return;
  const o = pose.q, i = j * 4;
  _qa.setFromAxisAngle(axis, angle); _qb.set(o[i], o[i + 1], o[i + 2], o[i + 3]);
  _qa.multiply(_qb); o[i] = _qa.x; o[i + 1] = _qa.y; o[i + 2] = _qa.z; o[i + 3] = _qa.w;
}
// post-multiply (rotation in the joint's own space)
export function addRotLocal(pose, j, axis, angle) {
  if (!angle) return;
  const o = pose.q, i = j * 4;
  _qa.setFromAxisAngle(axis, angle); _qb.set(o[i], o[i + 1], o[i + 2], o[i + 3]);
  _qb.multiply(_qa); o[i] = _qb.x; o[i + 1] = _qb.y; o[i + 2] = _qb.z; o[i + 3] = _qb.w;
}

// Locomotion blend space. Game speeds (m/s) for each clip band.
export const LOCO = [
  { clip: 'idle', speed: 0 },
  { clip: 'walk', speed: 1.6 },
  { clip: 'run', speed: 4.2 },   // 16_35 run/jog
  { clip: 'jog', speed: 6.0 },   // 35_17 run/jog (faster subject)
  { clip: 'sprint', speed: 8.2 },// 09_01 run
];
