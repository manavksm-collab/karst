// Broadcast-style cameras: wide 'broadcast', closer 'tele', behind-the-player 'pro',
// plus cinematic shots for replays and goal celebrations.
import * as THREE from 'three';
import { PITCH, clamp, lerp } from './config.js';

export const CAM_MODES = ['broadcast', 'tele', 'pro'];
export class GameCamera {
  constructor(camera) { this.cam = camera; this.mode = 'broadcast'; this.focus = new THREE.Vector3(); this.pos = new THREE.Vector3(0, 30, 70); this.look = new THREE.Vector3(); this.inited = false; }
  cycle() { this.mode = CAM_MODES[(CAM_MODES.indexOf(this.mode) + 1) % CAM_MODES.length]; return this.mode; }
  update(dt, match, cinematic = null) {
    const ball = match.ball, ctl = match.controlled;
    const f = ball.pos.clone().addScaledVector(new THREE.Vector3(ball.vel.x, 0, ball.vel.z), 0.35);
    if (ctl && this.mode !== 'pro') f.lerp(ctl.pos, 0.2);
    f.x = clamp(f.x, -PITCH.halfL - 2, PITCH.halfL + 2); f.z = clamp(f.z, -PITCH.halfW, PITCH.halfW); f.y = 0;
    const k = this.inited ? 1 - Math.exp(-dt * 3.2) : 1;
    this.focus.lerp(f, k);
    let pos, look, fov;
    if (cinematic) ({ pos, look, fov } = cinematic);
    else if (this.mode === 'pro' && ctl) {
      const dir = match.teams[ctl.team].dir;
      pos = new THREE.Vector3(ctl.pos.x - dir * 13, 6.5, ctl.pos.z * 0.85); look = new THREE.Vector3(ctl.pos.x + dir * 10, 0.5, ctl.pos.z); fov = 50;
    } else {
      const tele = this.mode === 'tele', H = tele ? 13 : 19, D = tele ? 20 : 28;
      pos = new THREE.Vector3(this.focus.x * 0.9, H, PITCH.halfW + D - this.focus.z * 0.1);
      look = new THREE.Vector3(this.focus.x, 0, this.focus.z * 0.72 + 2); fov = tele ? 33 : 31;
    }
    const kp = cinematic || !this.inited ? 1 : 1 - Math.exp(-dt * 4);
    this.pos.lerp(pos, kp); this.look.lerp(look, cinematic || !this.inited ? 1 : 1 - Math.exp(-dt * 5)); this.inited = true;
    this.cam.position.copy(this.pos); this.cam.lookAt(this.look);
    if (Math.abs(this.cam.fov - fov) > 0.01) { this.cam.fov = lerp(this.cam.fov, fov, cinematic ? 1 : Math.min(1, dt * 3)); this.cam.updateProjectionMatrix(); }
  }
  // world move vector from screen-space stick (x right, y up)
  toWorld(x, y) {
    const f = new THREE.Vector3(); this.cam.getWorldDirection(f); f.y = 0; f.normalize();
    const r = new THREE.Vector3().crossVectors(f, new THREE.Vector3(0, 1, 0)).normalize();
    return r.multiplyScalar(x).addScaledVector(f, y);
  }
}
