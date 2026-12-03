// Footballer: movement model + mocap-driven animation with procedural layers.
import * as THREE from 'three';
import { blendPose, copyPose, addRot, LOCO } from './anim.js';
import { buildPlayer, numberDecal } from './player-model.js';
import { clamp, lerp, angDiff } from './config.js';

const AX = new THREE.Vector3(1, 0, 0), AY = new THREE.Vector3(0, 1, 0), AZ = new THREE.Vector3(0, 0, 1);
const CAD = { idle: 0.45, walk: 0.95, run: 1.32, jog: 1.45, sprint: 1.62 };
const _q = new THREE.Quaternion(), _q2 = new THREE.Quaternion();

let blobTex = null;
function shadowBlob() {
  if (!blobTex) { const c = document.createElement('canvas'); c.width = c.height = 64; const x = c.getContext('2d'); const g = x.createRadialGradient(32, 32, 0, 32, 32, 32); g.addColorStop(0, 'rgba(0,0,0,0.55)'); g.addColorStop(1, 'rgba(0,0,0,0)'); x.fillStyle = g; x.fillRect(0, 0, 64, 64); blobTex = new THREE.CanvasTexture(c); }
  return new THREE.MeshBasicMaterial({ map: blobTex, transparent: true, depthWrite: false, opacity: 0.32 });
}

export class Footballer {
  constructor(game, team, data, kit, idx) {
    const lib = game.lib;
    this.game = game; this.lib = lib; this.team = team; this.data = data; this.idx = idx;
    this.role = data.role; this.isGK = data.role === 'GK';
    const { mesh, bones } = buildPlayer(game.rig, kit, data.look);
    this.root = new THREE.Group(); this.root.add(mesh); game.scene.add(this.root);
    this.mesh = mesh; this.bones = bones;
    const num = numberDecal(data.num, kit.num || '#fff', kit.numOut || '#000'); num.rotation.y = Math.PI; num.position.set(0, 0.07, -0.124); bones[lib.index.Spine1].add(num);
    this.J = Object.fromEntries(Object.entries(lib.index));
    this.pos = new THREE.Vector3(); this.vel = new THREE.Vector3(); this.heading = 0;
    this.wantVel = new THREE.Vector3(); this.wantFace = null; this.sprint = false;
    this.state = 'normal'; this.stateT = 0; this.action = null; this.special = null;
    this.phase = Math.random(); this.stamina = 1; this.turnRate = 0; this.accel = 0;
    this.pose = lib.newPose(); this.pa = lib.newPose(); this.pb = lib.newPose(); this.pc = lib.newPose(); this.frozen = lib.newPose();
    this.lean = 0; this.pitch = 0; this.headYaw = 0; this.visOff = new THREE.Vector3();
    this.speedMul = 1; this.cooldown = 0; this.stun = 0;
    // fake floodlight shadows (four soft blobs) at night
    this.blobs = [];
    if (game.night) for (let i = 0; i < 4; i++) { const m = new THREE.Mesh(new THREE.PlaneGeometry(0.55, 2.4), shadowBlob()); m.rotation.x = -Math.PI / 2; m.rotation.z = Math.PI / 4 + i * Math.PI / 2; m.position.y = 0.012; game.scene.add(m); this.blobs.push(m); }
  }

  get speed() { return Math.hypot(this.vel.x, this.vel.z); }
  forward(out = new THREE.Vector3()) { return out.set(Math.sin(this.heading), 0, Math.cos(this.heading)); }
  get busy() { return this.state !== 'normal' && this.state !== 'hold' && this.state !== 'celebrate'; }
  get canAct() { return this.state === 'normal' && this.stun <= 0; }

  maxSpeed(withBall) {
    const d = this.data, pace = 0.84 + d.pace / 100 * 0.22, st = 0.82 + 0.18 * this.stamina;
    let s = this.sprint ? 8.3 * pace : 5.6 + pace * 0.3;
    if (withBall) s *= this.sprint ? 0.9 + d.dribble / 1000 : 0.95;
    if (this.isGK && !this.sprint) s *= 0.9;
    return s * st * this.speedMul;
  }

  setState(s, opts = {}) { this.state = s; this.stateT = 0; Object.assign(this, { special: opts.special ?? null }); if (s !== 'kick') this.action = null; }

  // ------------------------------------------------------------------ movement
  update(dt) {
    this.stateT += dt; this.cooldown = Math.max(0, this.cooldown - dt); this.stun = Math.max(0, this.stun - dt);
    const st = this.state;
    let target = this.wantVel, maxA = 9, faceRate = 1;
    if (st === 'kick') {
      const a = this.action; a.t += dt * a.scale;
      if (!a.fired && a.t >= a.hit) { a.fired = true; a.onHit && a.onHit(); }
      if (a.t >= a.end) { this.state = 'normal'; this.action = null; }
      target = this.wantVel.clone().multiplyScalar(0.25); maxA = 12; faceRate = 0.4;
    } else if (st === 'slide') {
      const s = this.speed; if (s > 0) this.vel.multiplyScalar(Math.max(0, s - 7 * dt) / s);
      if (this.stateT > 0.85) this.startGetUp();
      target = null;
    } else if (st === 'down' || st === 'dive' || st === 'wall') {
      const s = this.speed; if (s > 0) this.vel.multiplyScalar(Math.max(0, s - (st === 'dive' ? 3.5 : 9) * dt) / s);
      if (st === 'down' && this.stateT > 1.25) this.startGetUp();
      if (st === 'dive' && this.stateT > 1.15) this.startGetUp();
      target = null;
    } else if (st === 'getup') {
      this.vel.multiplyScalar(Math.exp(-10 * dt)); target = null;
      if (this.stateT > 0.55) { this.state = this.holding ? 'hold' : 'normal'; this.stateT = 0; }
    } else if (st === 'throw') {
      target = null; this.vel.multiplyScalar(Math.exp(-12 * dt));
    }
    if (this.stun > 0 && target) target = target.clone().multiplyScalar(0.45);
    if (target) {
      const dvx = target.x - this.vel.x, dvz = target.z - this.vel.z, dl = Math.hypot(dvx, dvz);
      const speeding = target.lengthSq() > this.vel.lengthSq();
      const a = (speeding ? 7.5 + this.data.pace / 30 : maxA + 2) * dt;
      if (dl > a) { this.vel.x += dvx / dl * a; this.vel.z += dvz / dl * a; } else { this.vel.x = target.x; this.vel.z = target.z; }
      this.accel = lerp(this.accel, speeding ? 1 : -1, dt * 4);
    }
    this.pos.x += this.vel.x * dt; this.pos.z += this.vel.z * dt;
    // facing
    const sp = this.speed;
    let want = this.wantFace;
    if (want == null) want = sp > 0.5 ? Math.atan2(this.vel.x, this.vel.z) : this.heading;
    if (st === 'normal' || st === 'kick' || st === 'hold' || st === 'celebrate') {
      const rate = lerp(10, 4.2, clamp(sp / 8, 0, 1)) * faceRate, d = angDiff(this.heading, want), step = clamp(d, -rate * dt, rate * dt);
      this.heading += step; this.turnRate = lerp(this.turnRate, step / dt, dt * 6);
    } else this.turnRate = lerp(this.turnRate, 0, dt * 6);
    // stamina
    if (this.sprint && sp > 6) this.stamina = Math.max(0, this.stamina - dt * 0.028); else this.stamina = Math.min(1, this.stamina + dt * (sp < 3 ? 0.03 : 0.012));
  }

  // ------------------------------------------------------------------ actions
  kick(clipName, { lead = 0.3, mirror = false, onHit, scale = 1 } = {}) {
    const c = this.lib.clips[clipName];
    const t0 = Math.max(0, c.hit - lead * scale);
    this.action = { clip: c, t0, t: t0, hit: c.hit, end: Math.min(c.duration - 0.02, c.hit + 0.55), mirror, onHit, fired: false, scale };
    this.state = 'kick'; this.stateT = 0;
  }
  slide() { copyPose(this.sampleClip('kick6', this.lib.clips.kick6.hit + 0.02, false), this.frozen); this.setState('slide'); }
  fall(dirSign = -1) { copyPose(this.pose, this.frozen); this.setState('down', { special: { dir: dirSign } }); this.stamina *= 0.97; }
  dive(side, height = 0.5) { copyPose(this.sampleClip('jump', 0.85, false), this.frozen); this.setState('dive', { special: { side, height } }); }
  startGetUp() { copyPose(this.pose, this.frozen); this.state = 'getup'; this.stateT = 0; if (!this.isGK) this.holding = false; }
  sampleClip(name, t, mirror) { return this.lib.sample(this.lib.clips[name], t, this.pc, mirror); }

  // ------------------------------------------------------------------ animation
  animate(dt, ballPos) {
    const lib = this.lib, sp = this.speed, J = this.J;
    // locomotion blend by speed band
    let i = 0; while (i < LOCO.length - 2 && sp > LOCO[i + 1].speed) i++;
    const A = LOCO[i], B = LOCO[i + 1], w = clamp((sp - A.speed) / (B.speed - A.speed), 0, 1);
    const cad = lerp(CAD[A.clip], CAD[B.clip], w) * (sp > 8.3 ? sp / 8.3 : 1);
    this.phase = (this.phase + dt * cad) % 1;
    const ca = lib.clips[A.clip], cb = lib.clips[B.clip];
    lib.sample(ca, A.clip === 'idle' ? (this.idleT = (this.idleT || Math.random() * 3) + dt) : this.phase * ca.duration, this.pa);
    lib.sample(cb, this.phase * cb.duration, this.pb);
    blendPose(this.pa, this.pb, w, this.pose);
    this.visOff.set(0, 0, 0);
    let rootPitch = 0, rootRoll = 0, rootY = null, arms = 0, armsFwd = 0;
    const st = this.state;
    if (st === 'kick' && this.action) {
      const a = this.action;
      lib.sample(a.clip, a.t, this.pb, a.mirror);
      const wIn = clamp((a.t - a.t0) / (0.09 * a.scale), 0, 1), wOut = clamp((a.end - a.t) / 0.22, 0, 1), wk = Math.min(wIn, wOut);
      blendPose(this.pose, this.pb, wk, this.pose);
    } else if (st === 'slide') {
      copyPose(this.frozen, this.pose); const k = clamp(this.stateT / 0.15, 0, 1);
      rootPitch = -1.15 * k; rootY = lerp(0.95, 0.36, k);
    } else if (st === 'down') {
      copyPose(this.frozen, this.pose); const k = clamp(this.stateT / 0.35, 0, 1), e = k * k;
      rootPitch = (this.special?.dir || -1) * 1.45 * e; rootY = lerp(0.95, 0.2, e);
    } else if (st === 'dive') {
      copyPose(this.frozen, this.pose); const s = this.special, k = clamp(this.stateT / 0.28, 0, 1), land = clamp((this.stateT - 0.55) / 0.25, 0, 1);
      rootRoll = -s.side * 1.35 * k; rootY = lerp(0.95, 0.55 + s.height * 0.8, Math.sin(k * Math.PI / 2)) * (1 - land) + 0.22 * land; arms = 1;
    } else if (st === 'getup') {
      const k = clamp(this.stateT / 0.55, 0, 1), e = k * k * (3 - 2 * k);
      blendPose(this.frozen, this.pose, e, this.pose); // frozen already holds the fallen root pose
    } else if (st === 'throw') {
      arms = this.stateT < 0.5 ? 1 : 0; armsFwd = this.stateT >= 0.5 ? 1 : 0;
    } else if (st === 'wall') { armsFwd = 0.4; }
    if (this.holding) armsFwd = 1;
    if (st === 'celebrate' && this.stateT % 3 < 2) arms = 0.65;

    // procedural layers
    const H = J.Hips;
    if (st === 'normal' || st === 'hold' || st === 'celebrate' || st === 'kick') {
      const lean = clamp(-this.turnRate * 0.045 * clamp(sp / 5, 0, 1.3), -0.32, 0.32);
      this.lean = lerp(this.lean, lean, dt * 8); this.pitch = lerp(this.pitch, clamp(this.accel * 0.08 * clamp(sp / 6, 0, 1), -0.08, 0.12), dt * 5);
      rootRoll += this.lean; rootPitch += this.pitch;
    }
    if (rootRoll) addRot(this.pose, H, AZ, rootRoll);
    if (rootPitch) addRot(this.pose, H, AX, -rootPitch);
    if (rootY != null) this.pose.y = rootY;
    if (arms > 0) this.armsTo(arms, 'up'); if (armsFwd > 0) this.armsTo(armsFwd, 'fwd');
    // head tracks the ball
    if (ballPos && st !== 'down' && st !== 'dive') {
      const dx = ballPos.x - this.pos.x, dz = ballPos.z - this.pos.z;
      const yaw = clamp(angDiff(this.heading, Math.atan2(dx, dz)), -1.1, 1.1);
      this.headYaw = lerp(this.headYaw, yaw, dt * 6);
      addRot(this.pose, J.Neck1, AY, this.headYaw * 0.55); addRot(this.pose, J.Head, AY, this.headYaw * 0.35);
      const pitch = clamp(Math.atan2(ballPos.y - 1.6, Math.hypot(dx, dz)), -0.5, 0.4); addRot(this.pose, J.Head, AX, -pitch * 0.6);
    }
    // apply
    const q = this.pose.q;
    for (let j = 0; j < this.bones.length; j++) this.bones[j].quaternion.set(q[j * 4], q[j * 4 + 1], q[j * 4 + 2], q[j * 4 + 3]);
    this.bones[0].position.set(0, this.pose.y, 0);
    const f = this.forward();
    this.root.position.set(this.pos.x + this.visOff.x, 0, this.pos.z + this.visOff.z);
    this.root.rotation.y = this.heading;
    for (let k = 0; k < this.blobs.length; k++) { const b = this.blobs[k], a = Math.PI / 4 + k * Math.PI / 2; b.position.set(this.pos.x + Math.cos(a) * 1.0, 0.012, this.pos.z + Math.sin(a) * 1.0); b.rotation.z = -a + Math.PI / 2; }
    void f;
  }

  armsTo(k, mode) {
    const J = this.J, q = this.pose.q;
    const set = (j, axis, ang) => { _q.setFromAxisAngle(axis, ang); _q2.set(q[j * 4], q[j * 4 + 1], q[j * 4 + 2], q[j * 4 + 3]).slerp(_q, k); q[j * 4] = _q2.x; q[j * 4 + 1] = _q2.y; q[j * 4 + 2] = _q2.z; q[j * 4 + 3] = _q2.w; };
    if (mode === 'up') { set(J.LeftShoulder, AZ, 0); set(J.RightShoulder, AZ, 0); set(J.LeftArm, AZ, 1.45); set(J.RightArm, AZ, -1.45); set(J.LeftForeArm, AZ, 0.15); set(J.RightForeArm, AZ, -0.15); }
    else { set(J.LeftShoulder, AZ, 0); set(J.RightShoulder, AZ, 0); set(J.LeftArm, AY, -1.35); set(J.RightArm, AY, 1.35); set(J.LeftForeArm, AY, -0.5); set(J.RightForeArm, AY, 0.5); }
  }

  // world position of the kicking area / hands
  footPoint(out = new THREE.Vector3(), d = 0.55) { return out.set(this.pos.x + Math.sin(this.heading) * d, 0, this.pos.z + Math.cos(this.heading) * d); }
  setVisible(v) { this.root.visible = v; for (const b of this.blobs) b.visible = v; }
}
