// Records the last seconds of play (positions + full mocap poses) for goal replays.
export class Replay {
  constructor(match, secs = 7, hz = 30) { this.m = match; this.max = Math.round(secs * hz); this.dt = 1 / hz; this.frames = []; this.acc = 0; }
  record(dt) {
    this.acc += dt; if (this.acc < this.dt) return; this.acc -= this.dt;
    const m = this.m, b = m.ball;
    this.frames.push({ b: [b.pos.x, b.pos.y, b.pos.z, b.q.x, b.q.y, b.q.z, b.q.w],
      p: m.players.map(p => ({ x: p.root.position.x, z: p.root.position.z, h: p.heading, y: p.pose.y, q: p.pose.q.slice() })) });
    if (this.frames.length > this.max) this.frames.shift();
  }
  apply(i) {
    const f = this.frames[Math.max(0, Math.min(this.frames.length - 1, Math.floor(i)))]; if (!f) return;
    const m = this.m, b = m.ball;
    b.mesh.position.set(f.b[0], f.b[1], f.b[2]); b.mesh.quaternion.set(f.b[3], f.b[4], f.b[5], f.b[6]);
    m.players.forEach((p, k) => { const s = f.p[k]; p.root.position.set(s.x, 0, s.z); p.root.rotation.y = s.h;
      for (let j = 0; j < p.bones.length; j++) p.bones[j].quaternion.set(s.q[j * 4], s.q[j * 4 + 1], s.q[j * 4 + 2], s.q[j * 4 + 3]); p.bones[0].position.set(0, s.y, 0); });
    return f;
  }
  get length() { return this.frames.length; }
}
