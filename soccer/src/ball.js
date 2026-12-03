// Ball physics: gravity, quadratic drag, Magnus lift from spin, bouncing and
// rolling on grass, posts/crossbar/nets. Also a trajectory predictor and a
// kick solver used by passing, shooting and the AI.
import * as THREE from 'three';
import { PITCH, GOAL, BALL_R } from './config.js';

const G = 9.81, DRAG = 0.0135, MAGNUS = 0.0034, ROLL = 0.95, REST = 0.56;
const POST_X = PITCH.halfL + GOAL.post;

export function ballTexture() {
  const w = 512, h = 256, c = document.createElement('canvas'); c.width = w; c.height = h; const x = c.getContext('2d');
  const img = x.createImageData(w, h);
  // icosahedron vertex directions -> dark panels (classic 32-panel look)
  const t = (1 + Math.sqrt(5)) / 2, V = [[-1, t, 0], [1, t, 0], [-1, -t, 0], [1, -t, 0], [0, -1, t], [0, 1, t], [0, -1, -t], [0, 1, -t], [t, 0, -1], [t, 0, 1], [-t, 0, -1], [-t, 0, 1]].map(v => { const l = Math.hypot(...v); return v.map(a => a / l); });
  for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) {
    const th = j / h * Math.PI, ph = i / w * Math.PI * 2, d = [Math.sin(th) * Math.cos(ph), Math.cos(th), Math.sin(th) * Math.sin(ph)];
    let best = 0, second = 0; for (const v of V) { const dd = d[0] * v[0] + d[1] * v[1] + d[2] * v[2]; if (dd > best) { second = best; best = dd; } else if (dd > second) second = dd; }
    const panel = best > 0.93, seam = Math.abs(best - second) < 0.012;
    const k = (j * w + i) * 4, col = panel ? [24, 28, 40] : seam ? [190, 190, 190] : [245, 245, 242];
    img.data[k] = col[0]; img.data[k + 1] = col[1]; img.data[k + 2] = col[2]; img.data[k + 3] = 255;
  }
  x.putImageData(img, 0, 0);
  const tex = new THREE.CanvasTexture(c); tex.colorSpace = THREE.SRGBColorSpace; tex.anisotropy = 8; return tex;
}

export class Ball {
  constructor(scene) {
    this.mesh = new THREE.Mesh(new THREE.SphereGeometry(BALL_R, 32, 20), new THREE.MeshStandardMaterial({ map: ballTexture(), roughness: 0.45 }));
    this.mesh.castShadow = true; scene.add(this.mesh);
    this.pos = new THREE.Vector3(0, BALL_R, 0); this.vel = new THREE.Vector3(); this.spin = new THREE.Vector3();
    this.owner = null; this.lastTouch = null; this.lastKick = null; this.inGoal = 0; this.events = [];
    this.q = new THREE.Quaternion();
  }
  place(x, z, y = BALL_R) { this.pos.set(x, y, z); this.vel.set(0, 0, 0); this.spin.set(0, 0, 0); this.inGoal = 0; }
  get onGround() { return this.pos.y <= BALL_R + 0.02 && Math.abs(this.vel.y) < 0.8; }
  get speed() { return this.vel.length(); }

  kick(vel, spin = null, by = null, type = 'pass') {
    this.vel.copy(vel); this.spin.copy(spin || new THREE.Vector3());
    this.owner = null; if (by) this.lastTouch = by;
    this.lastKick = { by, type, t: performance.now(), from: this.pos.clone() };
    this.events.push({ type: 'kick', power: vel.length(), kind: type });
  }

  step(dt) { stepBall(this.pos, this.vel, this.spin, dt, this); }

  updateVisual(dt) {
    this.mesh.position.copy(this.pos);
    // rolling: angular velocity from ground contact, airborne: stored spin
    const w = this.onGround ? new THREE.Vector3(this.vel.z, 0, -this.vel.x).divideScalar(BALL_R) : this.spin;
    const a = w.length() * dt; if (a > 1e-5) { const dq = new THREE.Quaternion().setFromAxisAngle(w.clone().normalize(), a); this.q.premultiply(dq); }
    this.mesh.quaternion.copy(this.q);
  }
}

// core integrator, shared by the live ball and the predictor (ev = null for prediction)
const _a = new THREE.Vector3(), _m = new THREE.Vector3();
export function stepBall(p, v, w, dt, ev) {
  const sp = v.length();
  // aerodynamic forces
  _a.set(0, -G, 0);
  if (sp > 0.1) { _a.addScaledVector(v, -DRAG * sp); _m.crossVectors(w, v).multiplyScalar(MAGNUS); _a.add(_m); }
  const airborne = p.y > BALL_R + 0.005 || v.y > 0.05;
  if (airborne) { v.addScaledVector(_a, dt); w.multiplyScalar(Math.exp(-0.25 * dt)); }
  else {
    // rolling on grass
    v.y = 0; p.y = BALL_R;
    const h = Math.hypot(v.x, v.z);
    if (h > 0) { const dec = (ROLL + DRAG * h * h * 0.6) * dt, k = Math.max(0, h - dec) / h; v.x *= k; v.z *= k; }
    w.multiplyScalar(Math.exp(-3 * dt));
    // sidespin keeps bending a rolling ball a little
    if (h > 1) { _m.crossVectors(w, v).multiplyScalar(MAGNUS * 0.5); v.x += _m.x * dt; v.z += _m.z * dt; }
  }
  const px = p.x, py = p.y, pz = p.z;
  p.addScaledVector(v, dt);
  // ground bounce
  if (p.y < BALL_R) {
    p.y = BALL_R;
    if (v.y < -1.2) { v.y = -v.y * REST; v.x *= 0.86; v.z *= 0.86; w.multiplyScalar(0.6); if (ev) ev.events.push({ type: 'bounce', power: -v.y }); }
    else v.y = 0;
  }
  // goal frame
  for (const s of [-1, 1]) {
    const gx = s * POST_X;
    if (Math.abs(p.x - gx) > 3) continue;
    for (const pzp of [-GOAL.halfW - GOAL.post, GOAL.halfW + GOAL.post]) { // posts
      if (p.y > GOAL.H + GOAL.post) continue;
      const dx = p.x - gx, dz = p.z - pzp, d = Math.hypot(dx, dz), r = BALL_R + GOAL.post;
      if (d < r && d > 1e-6) { const nx = dx / d, nz = dz / d, vn = v.x * nx + v.z * nz; if (vn < 0) { v.x -= (1 + 0.6) * vn * nx; v.z -= (1 + 0.6) * vn * nz; if (ev) ev.events.push({ type: 'post', power: -vn }); } p.x = gx + nx * r; p.z = pzp + nz * r; }
    }
    if (Math.abs(p.z) < GOAL.halfW + GOAL.post) { // crossbar
      const dx = p.x - gx, dy = p.y - (GOAL.H + GOAL.post), d = Math.hypot(dx, dy), r = BALL_R + GOAL.post;
      if (d < r && d > 1e-6) { const nx = dx / d, ny = dy / d, vn = v.x * nx + v.y * ny; if (vn < 0) { v.x -= 1.6 * vn * nx; v.y -= 1.6 * vn * ny; if (ev) ev.events.push({ type: 'post', power: -vn, bar: true }); } p.x = gx + nx * r; p.y = GOAL.H + GOAL.post + ny * r; }
    }
    // nets: inside the goal volume the net soaks up the ball
    const inX = s * p.x > PITCH.halfL && s * p.x < PITCH.halfL + GOAL.depth, inZ = Math.abs(p.z) < GOAL.halfW, inY = p.y < GOAL.H;
    const wasMouth = s * px <= PITCH.halfL + 0.02;
    if (inX && inZ && inY) {
      if (ev && !ev.inGoal && wasMouth) { ev.inGoal = s; }
      const back = PITCH.halfL + GOAL.depth - BALL_R;
      if (s * p.x > back) { p.x = s * back; if (ev) ev.events.push({ type: 'net', power: Math.abs(v.x), y: p.y, z: p.z, side: s }); v.x *= -0.12; v.y *= 0.5; v.z *= 0.5; }
      if (Math.abs(p.z) > GOAL.halfW - BALL_R) { p.z = Math.sign(p.z) * (GOAL.halfW - BALL_R); v.z *= -0.15; v.x *= 0.6; }
      if (p.y > GOAL.H - BALL_R) { p.y = GOAL.H - BALL_R; v.y *= -0.1; }
    } else {
      // outside: side nets / roof net block a ball trying to enter from beside or above
      const wasInside = s * px > PITCH.halfL && s * px < PITCH.halfL + GOAL.depth && Math.abs(pz) < GOAL.halfW && py < GOAL.H;
      if (!wasInside && s * p.x > PITCH.halfL && s * p.x < PITCH.halfL + GOAL.depth) {
        if (Math.abs(pz) >= GOAL.halfW && Math.abs(p.z) < GOAL.halfW + BALL_R && p.y < GOAL.H) { p.z = Math.sign(pz) * (GOAL.halfW + BALL_R); v.z *= -0.15; v.x *= 0.5; }
        if (py >= GOAL.H && p.y < GOAL.H + BALL_R && Math.abs(p.z) < GOAL.halfW) { p.y = GOAL.H + BALL_R; v.y = Math.abs(v.y) * 0.15; v.x *= 0.6; v.z *= 0.6; }
      }
    }
  }
}

// predict ball path: returns array of {t, p:Vector3} every `step` seconds
export function predict(ball, secs = 3.5, step = 1 / 30) {
  const p = ball.pos.clone(), v = ball.vel.clone(), w = ball.spin.clone(), out = [{ t: 0, p: p.clone(), v: v.clone() }];
  const sub = 4, dt = step / sub;
  for (let t = step; t <= secs; t += step) { for (let k = 0; k < sub; k++) stepBall(p, v, w, dt, null); out.push({ t, p: p.clone(), v: v.clone() }); if (v.lengthSq() < 0.01 && p.y <= BALL_R + 0.01) break; }
  return out;
}

// Find launch velocity so a ball of given speed (and spin) passes through `to`.
// Searches elevation; returns {vel, ok}
export function solveShot(from, to, speed, spin = new THREE.Vector3()) {
  const flat = new THREE.Vector3(to.x - from.x, 0, to.z - from.z), dist = flat.length(); flat.normalize();
  let lo = -0.2, hi = 0.9, best = null;
  const trial = el => {
    const v = flat.clone().multiplyScalar(Math.cos(el) * speed); v.y = Math.sin(el) * speed;
    const p = from.clone(), vv = v.clone(), w = spin.clone(); const dt = 1 / 120;
    for (let i = 0; i < 600; i++) { stepBall(p, vv, w, dt, null); const along = (p.x - from.x) * flat.x + (p.z - from.z) * flat.z; if (along >= dist) return { y: p.y, v, lat: (p.x - to.x) * -flat.z + (p.z - to.z) * flat.x }; if (vv.lengthSq() < 0.5) break; }
    return { y: -10, v, lat: 0 };
  };
  for (let i = 0; i < 14; i++) { const mid = (lo + hi) / 2, r = trial(mid); best = r; if (r.y < to.y) lo = mid; else hi = mid; }
  return { vel: best.v, ok: best.y > -5, lat: best.lat };
}

// lofted ball landing at `to` (ground) with a given apex-ish elevation
export function solveLob(from, to, elevation = 0.62, spin = new THREE.Vector3()) {
  const flat = new THREE.Vector3(to.x - from.x, 0, to.z - from.z), dist = flat.length(); flat.normalize();
  let lo = 3, hi = 40, v = null;
  for (let i = 0; i < 16; i++) {
    const s = (lo + hi) / 2; const vv = flat.clone().multiplyScalar(Math.cos(elevation) * s); vv.y = Math.sin(elevation) * s;
    const p = from.clone(), q = vv.clone(), w = spin.clone(); let land = 0;
    for (let k = 0; k < 900; k++) { const py = p.y; stepBall(p, q, w, 1 / 120, null); if (k > 5 && py > BALL_R + 0.003 && p.y <= BALL_R + 0.003) { land = (p.x - from.x) * flat.x + (p.z - from.z) * flat.z; break; } }
    v = vv; if (land < dist) lo = s; else hi = s;
  }
  return v;
}
