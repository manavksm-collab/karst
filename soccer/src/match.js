// Match engine: possession, dribbling, passing/shooting, tackles, saves,
// rules (goals, out of play, offside, fouls), restarts, clock, stats, user control.
import * as THREE from 'three';
import { PITCH, GOAL, BOX, BALL_R, PLAYER_R, DIFFICULTY, clamp, lerp, rnd, angDiff } from './config.js';
import { Ball, predict, solveShot, solveLob } from './ball.js';
import { Footballer } from './actor.js';
import { makeSquad, GK_KITS, FORMATIONS } from './teams.js';
import { teamThink, carrierThink, gkThink, prog, fromProg, goalOf, ownGoal, anchor, offsideLine, intercept, steer, inOwnBox } from './ai.js';

const V = (x = 0, z = 0, y = 0) => new THREE.Vector3(x, y, z);
const HL = PITCH.halfL, HW = PITCH.halfW;

export class Match {
  constructor(game, { home, away, homeKit = 'home', awayKit = 'away', difficulty = 'pro', minutes = 6, userSide = 0 }) {
    this.game = game; this.scene = game.scene;
    this.diff = DIFFICULTY[difficulty]; this.userSide = userSide;
    this.minutes = minutes; this.timeScale = 90 / (minutes * 60); // game minutes per real second... (minutes per sec)
    this.ball = new Ball(this.scene);
    this.teams = [home, away].map((def, side) => {
      const kit = side === 0 ? def[homeKit] : def[awayKit];
      const squad = makeSquad(def);
      const t = { side, def, kit, dir: side === 0 ? 1 : -1, score: 0, players: [], callPress: false,
        stats: { poss: 0, shots: 0, onTarget: 0, passes: 0, passOk: 0, fouls: 0, corners: 0, offsides: 0 } };
      squad.forEach((d, i) => {
        const k = d.role === 'GK' ? GK_KITS[side === 0 ? 0 : 1] : kit;
        const p = new Footballer(game, side, d, k, i); t.players.push(p);
      });
      return t;
    });
    this.players = this.teams.flatMap(t => t.players);
    this.clock = 0; this.half = 1; this.added = rnd(1, 3);
    this.state = 'kickoff'; this.stateT = 0; this.restart = null; this.events = [];
    this.controlled = null; this.userIdle = true; this.path = predict(this.ball, 3);
    this.pathT = 0; this.aiT = 0; this.lastTouchTeam = 0; this.offsideSet = null; this.excite = 0.2;
    this.kickoff(0);
  }

  isUser(p) { return !this.autoplay && p === this.controlled; }
  diffFor(team) { return team.side === this.userSide ? DIFFICULTY.pro : this.diff; }
  passInFlight(team) { return !!(this.ball.pass && this.ball.pass.team === team.side && !this.ball.owner); }
  emit(type, data = {}) { this.events.push({ type, ...data }); }
  get userTeam() { return this.teams[this.userSide]; }

  // ------------------------------------------------------------------ restarts
  place(team, phase, opts = {}) {
    for (const p of team.players) {
      let a = anchor(this, team, p, phase);
      if (opts.ownHalf) { if (a.x * team.dir > -1) a.x = -team.dir * rnd(1.5, 6); if (!opts.kicking && a.distanceTo(V()) < 9.6) a.setLength(10); }
      p.pos.copy(a); p.vel.set(0, 0, 0); p.heading = Math.atan2(team.dir, 0); p.setState('normal'); p.wantVel.set(0, 0, 0); p.holding = false; p.saveDecided = false; p.stun = 0;
    }
  }
  kickoff(side) {
    const ball = this.ball; ball.place(0, 0); ball.owner = null; ball.pass = null;
    for (const t of this.teams) this.place(t, 'loose', { ownHalf: true, kicking: t.side === side });
    const t = this.teams[side], fw = t.players.filter(p => /ST|AM|CM/.test(p.data.role)).slice(0, 2);
    fw[0].pos.set(-t.dir * 0.4, 0, 0.3); fw[1].pos.set(-t.dir * 6, 0, -4);
    this.restart = { type: 'kickoff', team: side, taker: fw[0], spot: V(0, 0), t: 0 };
    this.state = 'restart'; this.stateT = 0; this.setControlledDefault(fw[0]);
    this.emit('whistle', { kind: 'short' });
  }
  setRestart(type, side, spot, extra = {}) {
    const ball = this.ball, team = this.teams[side], opp = this.teams[1 - side];
    ball.owner = null; ball.pass = null; ball.vel.set(0, 0, 0); ball.spin.set(0, 0, 0);
    this.place(team, 'att'); this.place(opp, 'def');
    let taker = null;
    if (type === 'goalkick') taker = team.players.find(p => p.isGK);
    else if (type === 'penalty') taker = [...team.players].filter(p => !p.isGK).sort((a, b) => b.data.shoot - a.data.shoot)[0];
    else taker = [...team.players].filter(p => !p.isGK).sort((a, b) => a.pos.distanceTo(spot) - b.pos.distanceTo(spot))[0];
    const goal = goalOf(team);
    if (type === 'corner') {
      const spots = [[3, -2], [6, 2.5], [11, 0], [7, -5], [14, 5], [17, -1]];
      const att = team.players.filter(p => p !== taker && !p.isGK).sort((a, b) => b.data.physical - a.data.physical).slice(0, 6);
      att.forEach((p, i) => p.pos.set(goal.x - team.dir * spots[i][0], 0, spots[i][1] * Math.sign(spot.z || 1) * -1 + rnd(-0.5, 0.5)));
      const def = opp.players.filter(p => !p.isGK).slice(0, 8);
      def.forEach((p, i) => { const m = att[i % att.length]; p.pos.copy(m.pos).add(V(team.dir * 0.8, rnd(-0.6, 0.6))); });
      const gk = opp.players.find(p => p.isGK); gk.pos.set(goal.x - team.dir * 0.8, 0, 0);
    }
    if (type === 'penalty') {
      for (const p of this.players) if (p !== taker && !p.isGK) { if (Math.abs(p.pos.x - goal.x) < BOX.depth + 1.5) p.pos.x = goal.x - team.dir * (BOX.depth + rnd(2, 6)); }
      const gk = opp.players.find(p => p.isGK); gk.pos.set(goal.x - team.dir * 0.3, 0, 0);
    }
    if (type === 'freekick' && extra.wall) {
      const toG = goal.clone().sub(spot).setY(0), dg = toG.length(); toG.normalize();
      if (dg < 32) {
        const n = dg < 22 ? 4 : 3, side = V(-toG.z, toG.x), c = spot.clone().addScaledVector(toG, 9.15);
        opp.players.filter(p => !p.isGK).sort((a, b) => a.pos.distanceTo(c) - b.pos.distanceTo(c)).slice(0, n)
          .forEach((p, i) => { p.pos.copy(c).addScaledVector(side, (i - (n - 1) / 2) * 0.62); p.setState('wall'); p.heading = Math.atan2(-toG.x, -toG.z); });
      }
    }
    // keep everyone else 9.15 m from the ball
    for (const p of opp.players) if (p.state !== 'wall' && p.pos.distanceTo(spot) < 9.2 && type !== 'throwin') { const d = p.pos.clone().sub(spot).setY(0); if (d.length() < 0.1) d.set(1, 0, 0); p.pos.copy(spot).addScaledVector(d.normalize(), 9.3); }
    const behind = type === 'throwin' ? V(0, Math.sign(spot.z) * 0.45) : goal.clone().sub(spot).setY(0).normalize().multiplyScalar(-0.75);
    taker.pos.copy(spot).add(behind); taker.vel.set(0, 0, 0);
    taker.heading = type === 'throwin' ? Math.atan2(0, -Math.sign(spot.z)) : Math.atan2(goal.x - spot.x, goal.z - spot.z);
    ball.place(spot.x, spot.z, type === 'throwin' ? 2.0 : BALL_R);
    if (type === 'throwin') { taker.setState('throw'); taker.stateT = 0.01; }
    this.restart = { type, team: side, taker, spot: spot.clone(), t: 0 };
    this.state = 'restart'; this.stateT = 0;
    if (team.side === this.userSide) this.setControlled(taker); else this.setControlledDefault();
    this.offsideSet = null;
  }

  // ------------------------------------------------------------------ main step
  step(dt, input) {
    this.stateT += dt;
    const ball = this.ball;
    // clock
    if (this.state === 'play' || this.state === 'restart') {
      this.clock += dt * this.timeScale;
      if (this.clock >= 45 + this.added && this.half === 1 && this.state === 'play' && !this.dangerous()) return this.halfTime();
      if (this.clock >= 90 + this.added && this.half === 2 && this.state === 'play' && !this.dangerous()) return this.fullTime();
    }
    if (ball.owner) this.teams[ball.owner.team].stats.poss += dt;
    this.excite = lerp(this.excite, this.targetExcite(), dt * 0.8);
    // path prediction for AI (refresh often)
    this.pathT -= dt; if (this.pathT <= 0) { this.path = predict(ball, 3.2); this.pathT = 0.08; }

    if (this.state === 'restart') this.stepRestart(dt, input);
    if (this.state === 'goal' || this.state === 'halftime' || this.state === 'fulltime') this.stepCelebration(dt);

    // user control
    if (this.state === 'play' || this.state === 'restart') this.userControl(dt, input);
    // AI
    if (this.state === 'play') {
      this.aiT -= dt;
      const think = this.aiT <= 0; if (think) this.aiT = 0.1;
      for (const t of this.teams) {
        if (think) teamThink(this, t, 0.1);
        const gk = t.players.find(p => p.isGK); if (!this.isUser(gk)) gkThink(this, t, gk, dt);
      }
      if (ball.owner && !this.isUser(ball.owner) && ball.owner.state !== 'hold') carrierThink(this, ball.owner, dt);
      if (ball.owner?.state === 'hold') this.gkHold(ball.owner, dt);
    }
    // move players
    for (const p of this.players) p.update(dt);
    this.separate();
    // ball
    if (ball.owner) this.dribble(ball.owner, dt);
    else if (this.state !== 'restart') { ball.step(dt); }
    if (this.state === 'play') { this.slides(dt); this.blocks(); this.saves(); this.acquire(dt); this.headers(); }
    this.handleBallEvents();
    if (this.state === 'play') this.rules();
  }

  targetExcite() {
    const b = this.ball, t = b.owner ? this.teams[b.owner.team] : null;
    let e = 0.25;
    if (t) { const pr = prog(t, b.pos.x); e += Math.max(0, pr - 0.65) * 1.6; }
    if (this.state === 'goal') e = 1;
    return clamp(e, 0, 1);
  }
  dangerous() { const b = this.ball; return Math.abs(b.pos.x) > HL - 20 && Math.abs(b.pos.z) < 20 && b.speed > 3; }

  // ------------------------------------------------------------------ restarts flow
  stepRestart(dt, input) {
    const r = this.restart, ball = this.ball, taker = r.taker; r.t += dt;
    // hold positions; taker stays at the ball
    for (const p of this.players) if (p !== taker && p.state !== 'wall') { p.wantVel.set(0, 0, 0); p.wantFace = Math.atan2(ball.pos.x - p.pos.x, ball.pos.z - p.pos.z); }
    if (taker.state !== 'throw') { taker.wantVel.set(0, 0, 0); }
    if (r.t < 1.0) return;
    const userTaking = taker.team === this.userSide;
    if ((!userTaking || this.autoplay) && r.t > 1.4 + rnd(0, 0.4)) this.aiTakeRestart(r);
    else if (userTaking && r.t > 7) this.aiTakeRestart(r); // auto after waiting
  }
  aiTakeRestart(r) {
    const team = this.teams[r.team], taker = r.taker, goal = goalOf(team);
    const mates = team.players.filter(p => p !== taker && !p.isGK);
    const pick = (maxD) => mates.filter(m => m.pos.distanceTo(taker.pos) < maxD).sort((a, b) => (prog(team, b.pos.x) - prog(team, a.pos.x)) * 0.5 + (Math.random() - 0.5))[0] || mates[0];
    this.state = 'play';
    switch (r.type) {
      case 'kickoff': { const back = mates.filter(m => m.pos.x * team.dir < 0).sort((a, b) => a.pos.distanceTo(taker.pos) - b.pos.distanceTo(taker.pos))[0]; this.pass(taker, back, 'ground'); break; }
      case 'throwin': this.throwIn(taker, pick(22)); break;
      case 'corner': if (Math.random() < 0.8) this.pass(taker, null, 'cross', V(goal.x - team.dir * rnd(5, 11), rnd(-6, 6))); else this.pass(taker, pick(18), 'ground'); break;
      case 'goalkick': { const m = Math.random() < 0.5 ? mates.find(q => q.data.role === 'CB') : pick(60); if (Math.random() < 0.5) this.pass(taker, m, 'ground'); else this.pass(taker, null, 'lob', V(fromProg(team, rnd(0.5, 0.65)), rnd(-15, 15))); break; }
      case 'penalty': this.shoot(taker, { z: (Math.random() < 0.5 ? -1 : 1) * rnd(1.5, 3.1), y: rnd(0.3, 1.6) }, rnd(0.6, 0.85)); break;
      case 'freekick': {
        const dg = goal.distanceTo(r.spot.clone().setY(0));
        if (dg < 30 && Math.abs(r.spot.z) < 20) this.shoot(taker, { z: (Math.random() < 0.5 ? -1 : 1) * rnd(2.2, 3.2), y: rnd(1.5, 2.2) }, 0.7, true);
        else this.pass(taker, pick(30), 'ground');
        break;
      }
    }
  }

  // ------------------------------------------------------------------ dribbling
  dribble(o, dt) {
    const b = this.ball;
    if (o.state === 'hold') { const f = o.forward(); b.pos.set(o.pos.x + f.x * 0.32, 1.05, o.pos.z + f.z * 0.32); b.vel.copy(o.vel); return; }
    if (o.state === 'throw') { b.pos.set(o.pos.x, 2.05, o.pos.z); b.vel.set(0, 0, 0); return; }
    const f = o.forward(), sp = o.speed;
    const target = V(o.pos.x + f.x * (0.38 + sp * 0.045), o.pos.z + f.z * (0.38 + sp * 0.045));
    o.touchT = (o.touchT || 0) - dt;
    if (o.state === 'kick' || sp < 2.2) {
      // close control / set for a kick: ball eased to the foot
      const k = o.state === 'kick' ? 14 : 9;
      b.vel.x = (target.x - b.pos.x) * k + o.vel.x * 0.8; b.vel.z = (target.z - b.pos.z) * k + o.vel.z * 0.8; b.vel.y = 0;
      b.pos.addScaledVector(b.vel, dt); b.pos.y = BALL_R;
    } else {
      const rel = V(b.pos.x - o.pos.x, b.pos.z - o.pos.z), ahead = rel.dot(f), lat = rel.x * f.z - rel.z * f.x;
      if (o.touchT <= 0 && (ahead < 0.42 + sp * 0.04 || Math.abs(lat) > 0.45)) {
        const want = o.wantVel.lengthSq() > 0.1 ? o.wantVel.clone().normalize() : f;
        const dir = f.clone().lerp(want, 0.5).normalize();
        // touch so the ball settles a set distance ahead by the next touch
        const T = clamp(0.48 - o.data.dribble / 380, 0.2, 0.42) * (o.sprint ? 1.3 : 1);
        const aheadWant = (o.sprint ? 1.3 : 0.75) + (1 - o.data.dribble / 100) * 0.4;
        const v = clamp(sp + (aheadWant - Math.max(0, ahead)) / T + 0.95 * T * 0.5, sp * 0.95, sp * 1.45 + 1);
        b.vel.set(dir.x * v, 0, dir.z * v); b.pos.y = BALL_R;
        o.touchT = T;
        this.emit('touch', { p: o });
      }
      b.step(dt);
    }
    const d = Math.hypot(b.pos.x - o.pos.x, b.pos.z - o.pos.z);
    if (d > 2.6 || b.pos.y > 1.5) { b.owner = null; }
  }

  // ------------------------------------------------------------------ possession
  acquire(dt) {
    const b = this.ball; if (b.owner) return;
    let best = null;
    for (const p of this.players) {
      if (p.cooldown > 0 || p.state === 'down' || p.state === 'slide' || p.state === 'getup' || p.state === 'wall') continue;
      if (p.state === 'kick' && !p.action?.fired) continue;
      const gkHands = p.isGK && inOwnBox(this.teams[p.team], p.pos) && !(p.saveWindow > 0 && p.saveWill === false);
      const fp = p.footPoint(undefined, 0.3), d = Math.hypot(b.pos.x - fp.x, b.pos.z - fp.z);
      const reachH = gkHands ? 2.5 : (b.speed < 14 ? 1.25 : 0.75), reachD = gkHands ? 1.1 : 0.72;
      if (d < reachD && b.pos.y < reachH) { if (!best || d < best.d) best = { p, d, gkHands }; }
    }
    if (!best) return;
    const p = best.p, rel = b.vel.clone().sub(p.vel).length();
    if (best.gkHands) { this.gkCatch(p); return; }
    // first touch quality
    const skill = (p.data.dribble + p.data.pass) / 200;
    const pOk = clamp(1.35 - rel / (20 + skill * 14), 0.25, 1);
    if (Math.random() > pOk) { // heavy touch / deflection
      b.vel.multiplyScalar(-0.25).add(V(rnd(-3, 3), rnd(-3, 3))).add(p.vel.clone().multiplyScalar(0.7)); b.vel.y = Math.abs(b.vel.y) * 0.3;
      p.cooldown = 0.35; b.lastTouch = p; this.lastTouchTeam = p.team; this.emit('touch', { p, heavy: true }); return;
    }
    this.gainPossession(p);
  }
  gainPossession(p) {
    const b = this.ball, prevTeam = this.lastTouchTeam;
    // offside: a player who was offside when the pass was played becomes involved
    if (this.offsideSet && this.offsideSet.team === p.team && this.offsideSet.players.has(p)) {
      this.teams[p.team].stats.offsides++; this.emit('offside', { p });
      return this.setRestart('freekick', 1 - p.team, p.pos.clone().setY(0), { indirect: true });
    }
    this.offsideSet = null;
    if (b.pass) { const t = this.teams[b.pass.team]; if (b.pass.team === p.team) t.stats.passOk++; b.pass = null; }
    b.owner = p; b.lastTouch = p; this.lastTouchTeam = p.team; p.touchT = 0.15; p.gotBallAt = performance.now();
    b.vel.y = 0; if (b.pos.y > 0.6) b.pos.y = BALL_R;
    if (p.team === this.userSide && !p.isGK) this.setControlled(p);
    if (prevTeam !== p.team) this.emit('turnover', { p });
  }
  gkCatch(gk) {
    const b = this.ball; this.offsideSet = null; b.pass = null;
    if (b.speed > 24 && Math.random() < 0.45) { // parry
      b.vel.set(-b.vel.x * 0.25, Math.abs(b.vel.y) * 0.4 + 2, b.vel.z * 0.3 + rnd(-6, 6)); gk.cooldown = 0.6; b.lastTouch = gk; this.lastTouchTeam = gk.team; this.emit('save', { gk, parry: true }); return;
    }
    b.owner = gk; b.lastTouch = gk; this.lastTouchTeam = gk.team; b.vel.set(0, 0, 0);
    if (gk.state !== 'dive') gk.setState('hold'); gk.holding = true; gk.holdT = 0;
    this.emit('save', { gk });
  }
  gkHold(gk, dt) {
    gk.holdT = (gk.holdT || 0) + dt; gk.wantVel.set(0, 0, 0);
    if (gk.state === 'dive' || gk.state === 'getup') return;
    if (gk.state !== 'hold') gk.setState('hold');
    if (this.isUser(gk)) return;
    if (gk.holdT > (gk.team === this.userSide ? 3.5 : 1.8)) {
      const team = this.teams[gk.team];
      const short = team.players.filter(p => !p.isGK && p.pos.distanceTo(gk.pos) < 32).sort((a, b) => this.openScore(team, b) - this.openScore(team, a))[0];
      gk.holding = false; gk.setState('normal');
      if (short && Math.random() < 0.4 && this.openScore(team, short) > 6) this.throwIn(gk, short, true);
      else this.pass(gk, null, 'lob', V(fromProg(team, rnd(0.52, 0.66)), rnd(-14, 14)));
    }
  }
  openScore(team, p) { let m = 99; for (const o of this.teams[1 - team.side].players) m = Math.min(m, o.pos.distanceTo(p.pos)); return m; }

  // ------------------------------------------------------------------ actions
  kickFoot(p) { // mirror kick animation if the ball is on the player's left
    const b = this.ball, f = p.forward(), rel = V(b.pos.x - p.pos.x, b.pos.z - p.pos.z);
    const side = rel.x * f.z - rel.z * f.x; // >0: ball to the right? (left-handed check)
    return side > 0.05 ? true : side < -0.05 ? false : Math.random() < 0.25; // ball on the left -> left foot (mirrored clip)
  }
  faceBall(p, target) { p.heading = p.heading + clamp(angDiff(p.heading, Math.atan2(target.x - p.pos.x, target.z - p.pos.z)), -1.2, 1.2); }

  pass(p, to, type = 'ground', at = null, power = null) {
    if (!p || (!p.canAct && p.state !== 'hold' && p.state !== 'throw')) return false;
    const b = this.ball, team = this.teams[p.team];
    const target = at ? at.clone() : to ? to.pos.clone().add(to.vel.clone().multiplyScalar(type === 'ground' ? 0.45 : 0.9)) : p.pos.clone().add(p.forward().multiplyScalar(20));
    target.y = 0;
    this.faceBall(p, target);
    const clip = type === 'cross' || type === 'lob' ? 'kick3' : type === 'through' ? 'kick5' : 'kick2';
    const lead = type === 'cross' || type === 'lob' ? 0.34 : 0.26;
    p.kick(clip, { lead, mirror: this.kickFoot(p), onHit: () => {
      if (b.owner !== p && Math.hypot(b.pos.x - p.pos.x, b.pos.z - p.pos.z) > 1.5) return; // whiff
      const tgt = to && type !== 'cross' && type !== 'lob' && !at ? to.pos.clone().add(to.vel.clone().multiplyScalar(0.5)).setY(0) : target;
      const press = this.pressure(p), acc = (1 - p.data.pass / 100) * 0.09 + press * 0.05 + (p.sprint ? 0.02 : 0);
      const dir = tgt.clone().sub(b.pos).setY(0), d = dir.length(); dir.normalize();
      const err = (Math.random() - 0.5) * 2 * acc; dir.applyAxisAngle(V(0, 0, 1).set(0, 1, 0), err);
      let vel;
      if (type === 'ground' || type === 'through') {
        const arrive = type === 'through' ? 7.5 : 6.5;
        let v0 = Math.sqrt(arrive * arrive + 2 * 1.25 * d) * (power ? lerp(0.85, 1.25, power) : 1) * (1 + (Math.random() - 0.5) * 0.06);
        v0 = clamp(v0, 7, 31); vel = dir.multiplyScalar(v0); vel.y = d > 22 ? 1.2 : 0.2;
      } else {
        const el = type === 'cross' ? 0.5 : 0.62;
        const land = b.pos.clone().setY(0).addScaledVector(dir, d * (1 + (Math.random() - 0.5) * acc * 1.5));
        vel = solveLob(b.pos.clone(), land, el, new THREE.Vector3(0, 0, 0));
      }
      b.kick(vel, null, p, type); this.lastTouchTeam = p.team;
      b.pass = { team: p.team, to: to || this.bestReceiver(p, target), from: p, type };
      team.stats.passes++;
      this.snapshotOffside(p);
      p.cooldown = 0.3;
      if (p.team === this.userSide && b.pass.to) this.setControlled(b.pass.to);
    } });
    return true;
  }
  bestReceiver(p, at) { return this.teams[p.team].players.filter(m => m !== p).sort((a, b) => a.pos.distanceTo(at) - b.pos.distanceTo(at))[0]; }

  throwIn(p, to, fromHands = false) {
    const b = this.ball, team = this.teams[p.team];
    p.setState('throw'); p.stateT = 0.5;
    setTimeout(() => {}, 0);
    const tgt = to ? to.pos.clone().add(to.vel.clone().multiplyScalar(0.5)).setY(0) : p.pos.clone().add(p.forward().multiplyScalar(12));
    const from = V(p.pos.x, p.pos.z, fromHands ? 1.6 : 2.0);
    const dir = tgt.clone().sub(from).setY(0), d = dir.length(); dir.normalize();
    const v = clamp(Math.sqrt(9.81 * d / Math.sin(2 * 0.5)) * 0.92, 6, fromHands ? 26 : 19);
    b.place(from.x, from.z, from.y); b.owner = null;
    b.kick(V(dir.x * v * Math.cos(0.5), dir.z * v * Math.cos(0.5), v * Math.sin(0.5)), null, p, 'throw');
    b.pass = { team: p.team, to, from: p, type: 'throw' }; this.lastTouchTeam = p.team; team.stats.passes++;
    p.cooldown = 0.5; this.offsideSet = null;
    setTimeout(() => { if (p.state === 'throw') p.setState('normal'); }, 450);
    if (p.team === this.userSide && to) this.setControlled(to);
    this.state = 'play';
  }

  shoot(p, aim, power = 0.75, finesse = false) {
    if (!p || (!p.canAct && p.state !== 'hold')) return false;
    const b = this.ball, team = this.teams[p.team], goal = goalOf(team);
    const target = V(goal.x + team.dir * 0.2, aim.z, aim.y);
    this.faceBall(p, target);
    const clip = power > 0.8 ? 'kick11' : 'kick6';
    p.kick(clip, { lead: 0.34, mirror: this.kickFoot(p), onHit: () => {
      if (b.owner !== p && Math.hypot(b.pos.x - p.pos.x, b.pos.z - p.pos.z) > 1.6) return;
      const press = this.pressure(p), skill = p.data.shoot / 100, airborne = b.pos.y > 0.45;
      const over = Math.max(0, power - 0.78) * 3.2;
      const sz = (1 - skill) * 1.7 + press * 0.9 + over * 0.7 + (p.sprint ? 0.3 : 0) + (airborne ? 0.6 : 0) + (finesse ? -0.2 : 0);
      const sy = (1 - skill) * 0.7 + over * 0.9 + press * 0.3 + (airborne ? 0.5 : 0);
      const t = target.clone(); t.z += gauss() * sz * 0.5; t.y = clamp(t.y + gauss() * sy * 0.6 + over * 0.6, 0.15, 4.5);
      let speed = lerp(17, 34, power) * (0.86 + skill * 0.18); if (finesse) speed *= 0.74;
      const from = b.pos.clone();
      let spin = new THREE.Vector3();
      if (finesse) { const curlTo = Math.sign((t.z - from.z) * team.dir || 1); spin.set(0, -curlTo * team.dir * 34, 0); }
      let sol = solveShot(from, t, speed, spin);
      for (let k = 0; k < 3 && sol.vel.y / sol.vel.length() > 0.38 && speed < 34; k++) { speed = Math.min(34, speed * 1.18); sol = solveShot(from, t, speed, spin); }
      if (finesse) { const t2 = t.clone(); t2.z -= sol.lat; sol = solveShot(from, t2, speed, spin); }
      b.kick(sol.vel, spin, p, 'shot'); this.lastTouchTeam = p.team; b.pass = null; this.offsideSet = null;
      team.stats.shots++; if (Math.abs(t.z) < GOAL.halfW && t.y < GOAL.H) team.stats.onTarget++;
      p.cooldown = 0.35; this.emit('shot', { p, power: speed });
    } });
    return true;
  }
  pressure(p) { let m = 99; for (const o of this.teams[1 - p.team].players) m = Math.min(m, o.pos.distanceTo(p.pos)); return clamp((3.5 - m) / 3.5, 0, 1); }

  snapshotOffside(passer) {
    const team = this.teams[passer.team], line = offsideLine(this, team), bp = prog(team, this.ball.pos.x);
    const set = new Set(team.players.filter(m => m !== passer && prog(team, m.pos.x) > 0.5 && prog(team, m.pos.x) > line + 0.004 && prog(team, m.pos.x) > bp + 0.004));
    this.offsideSet = set.size ? { team: passer.team, players: set } : null;
  }

  standingTackle(d) {
    if (!d.canAct || d.cooldown > 0) return;
    const b = this.ball, o = b.owner; d.cooldown = 0.9;
    d.kick('kick1', { lead: 0.2, mirror: Math.random() < 0.5, onHit: () => {
      const owner = b.owner; if (!owner || owner.team === d.team) return;
      const dist = Math.hypot(b.pos.x - d.pos.x, b.pos.z - d.pos.z); if (dist > 1.5) { d.stun = 0.45; return; }
      const behind = owner.forward().dot(d.pos.clone().sub(owner.pos).setY(0).normalize()) < -0.5;
      const pWin = clamp(0.42 + (d.data.defend - owner.data.dribble) / 100 * 0.8 - (behind ? 0.25 : 0) + (owner.sprint ? 0.1 : 0), 0.12, 0.85);
      if (Math.random() < pWin) {
        b.owner = null; owner.stun = 0.45; this.lastTouchTeam = d.team; b.lastTouch = d;
        b.vel.copy(d.forward().multiplyScalar(rnd(2, 5))).add(V(rnd(-1.5, 1.5), rnd(-1.5, 1.5))); b.vel.y = 0;
        if (Math.random() < 0.45) this.gainPossession(d);
        this.emit('tackle', { d, won: true });
      } else if (behind && Math.random() < 0.4) this.foul(d, owner);
      else { d.stun = 0.5; this.emit('tackle', { d, won: false }); }
    } });
    void o;
  }
  slideTackle(d) {
    if (!d.canAct || d.cooldown > 0) return;
    d.slide(); d.vel.copy(d.forward().multiplyScalar(Math.max(6.5, d.speed + 1))); d.cooldown = 1.6; d.slideHit = false;
    this.emit('slide', { d });
  }
  slides() {
    const b = this.ball;
    for (const d of this.players) {
      if (d.state !== 'slide' || d.slideHit || d.stateT > 0.75) continue;
      const foot = d.footPoint(undefined, 0.85);
      const owner = b.owner, ballD = Math.hypot(b.pos.x - foot.x, b.pos.z - foot.z);
      const opp = this.players.find(o => o.team !== d.team && o.state !== 'down' && Math.hypot(o.pos.x - foot.x, o.pos.z - foot.z) < 0.7);
      if (ballD < 0.9 && b.pos.y < 0.6 && (!owner || owner.team !== d.team)) {
        d.slideHit = true; if (owner) owner.stun = 0.4; b.owner = null; b.lastTouch = d; this.lastTouchTeam = d.team;
        b.vel.copy(d.forward().multiplyScalar(rnd(5, 9))).add(V(rnd(-2.5, 2.5), rnd(-2.5, 2.5))); b.vel.y = rnd(0, 1.5); b.pass = null;
        this.emit('tackle', { d, won: true, slide: true });
        if (opp && opp === owner && Math.random() < 0.25) opp.fall(-1);
      } else if (opp && (opp === owner || opp.pos.distanceTo(b.pos) < 3)) {
        d.slideHit = true; opp.fall(Math.random() < 0.5 ? 1 : -1);
        if (owner === opp || Math.random() < 0.7) this.foul(d, opp);
      }
    }
  }
  foul(d, victim) {
    const t = this.teams[victim.team]; this.teams[d.team].stats.fouls++;
    const spot = victim.pos.clone().setY(0); spot.x = clamp(spot.x, -HL + 1, HL - 1); spot.z = clamp(spot.z, -HW + 1, HW - 1);
    const goal = goalOf(t), inBox = Math.abs(spot.x - goal.x) < BOX.depth && Math.abs(spot.z) < BOX.halfW;
    victim.fall(-1);
    this.emit('foul', { d, victim, penalty: inBox });
    this.pendingRestart = { at: this.stateT + 1.2, fn: () => inBox ? this.setRestart('penalty', t.side, V(goal.x - t.dir * BOX.spot, 0)) : this.setRestart('freekick', t.side, spot, { wall: true }) };
    this.state = 'stopped';
  }

  blocks() {
    const b = this.ball; if (b.owner || b.speed < 11) return;
    const kicker = b.lastKick?.by;
    for (const p of this.players) {
      if (p === kicker && performance.now() - b.lastKick.t < 400) continue;
      if (p.isGK || p.state === 'down' || p.blockT > 0) continue;
      const dx = b.pos.x - p.pos.x, dz = b.pos.z - p.pos.z;
      if (dx * dx + dz * dz < 0.36 * 0.36 && b.pos.y < 1.85 && b.pos.y > 0.15) {
        p.blockT = 0.4; setTimeout(() => { p.blockT = 0; }, 400);
        const n = V(dx, dz).normalize(), vn = b.vel.dot(n);
        b.vel.addScaledVector(n, -1.4 * Math.min(0, vn)).multiplyScalar(0.38).add(V(rnd(-2, 2), rnd(-2, 2), rnd(0, 2)));
        b.lastTouch = p; this.lastTouchTeam = p.team; b.pass = null; this.emit('block', { p });
      }
    }
  }
  saves() {
    const b = this.ball; if (b.owner) return;
    for (const t of this.teams) {
      const gk = t.players.find(p => p.isGK); if (gk.state !== 'dive' || !gk.special) continue;
      const k = Math.min(1, gk.stateT / 0.28), side = gk.special.side;
      // hands position: lateral along dive direction, at dive height
      const lat = V(-Math.cos(gk.heading), Math.sin(gk.heading)).multiplyScalar(-side * 1.1 * k);
      const hand = V(gk.pos.x + lat.x, gk.pos.z + lat.z, 0.5 + gk.special.height * 1.6 * k);
      if (b.pos.distanceTo(hand) < 0.75 && gk.stateT < 0.9) {
        if (gk.saveWill === false) continue;
        if (b.speed < 20 && Math.random() < 0.55) { this.gkCatch(gk); gk.holding = true; }
        else { b.vel.set(-b.vel.x * 0.3, Math.abs(b.vel.y) * 0.5 + rnd(1, 3), b.vel.z * 0.4 + side * rnd(-6, 6)); b.lastTouch = gk; this.lastTouchTeam = gk.team; this.emit('save', { gk, parry: true }); }
        gk.saveWill = null; b.pass = null;
      }
    }
  }
  headers() {
    const b = this.ball; if (b.owner || b.pos.y < 1.35 || b.pos.y > 2.75 || b.speed < 4) return;
    for (const p of this.players) {
      if (!p.canAct || p.isGK && inOwnBox(this.teams[p.team], p.pos) || p.cooldown > 0) continue;
      const d = Math.hypot(b.pos.x - p.pos.x, b.pos.z - p.pos.z); if (d > 0.75) continue;
      const team = this.teams[p.team], goal = goalOf(team);
      p.cooldown = 0.5; this.lastTouchTeam = p.team; b.lastTouch = p;
      p.kick('jump', { lead: 0.0, onHit: null }); p.action.t = 0.35; p.action.t0 = 0.35; p.action.hit = 99; p.action.end = 1.4;
      const attacking = Math.abs(p.pos.x - goal.x) < 18 && Math.abs(p.pos.z) < 15;
      let vel;
      if (attacking) { const tgt = V(goal.x, rnd(-3, 3), rnd(0.3, 2.1)); vel = tgt.sub(b.pos).normalize().multiplyScalar(rnd(11, 16) * (0.8 + p.data.physical / 400)); team.stats.shots++; this.emit('shot', { p, header: true }); }
      else { const away = goal.clone().sub(p.pos).setY(0).normalize(); vel = away.multiplyScalar(rnd(12, 17)); vel.y = rnd(3, 6); }
      b.kick(vel, null, p, attacking ? 'shot' : 'header'); b.pass = null; this.offsideSet = null;
      this.emit('header', { p });
      return;
    }
  }

  // ------------------------------------------------------------------ physics between players
  separate() {
    const P = this.players;
    for (let i = 0; i < P.length; i++) for (let j = i + 1; j < P.length; j++) {
      const a = P[i], c = P[j], dx = c.pos.x - a.pos.x, dz = c.pos.z - a.pos.z, d2 = dx * dx + dz * dz, r = PLAYER_R * 2;
      if (d2 < r * r && d2 > 1e-6) { const d = Math.sqrt(d2), push = (r - d) / 2, nx = dx / d, nz = dz / d; a.pos.x -= nx * push; a.pos.z -= nz * push; c.pos.x += nx * push; c.pos.z += nz * push; }
    }
    for (const p of P) { p.pos.x = clamp(p.pos.x, -HL - 6, HL + 6); p.pos.z = clamp(p.pos.z, -HW - 5, HW + 5); }
  }

  // ------------------------------------------------------------------ rules
  handleBallEvents() {
    const b = this.ball;
    for (const e of b.events) {
      if (e.type === 'net') this.game.stadium.netHit(e.side, e.y, e.z, e.power);
      this.emit('ball', e);
    }
    b.events.length = 0;
  }
  rules() {
    const b = this.ball;
    if (this.pendingRestart) return;
    // goal: whole ball over the line between the posts, under the bar
    if (b.inGoal) {
      const side = b.inGoal, scorer = this.teams.find(t => t.dir === side);
      scorer.score++; b.inGoal = 0; this.goal(scorer); return;
    }
    if (Math.abs(b.pos.z) > HW + BALL_R) {
      const last = this.lastTouchTeam, x = clamp(b.pos.x, -HL + 1, HL - 1);
      this.emit('out'); this.stop(() => this.setRestart('throwin', 1 - last, V(x, Math.sign(b.pos.z) * HW)));
      return;
    }
    if (Math.abs(b.pos.x) > HL + BALL_R && !(Math.abs(b.pos.z) < GOAL.halfW && b.pos.y < GOAL.H)) {
      const side = Math.sign(b.pos.x), defTeam = this.teams.find(t => -t.dir === side), attTeam = this.teams[1 - defTeam.side];
      this.emit('out');
      if (this.lastTouchTeam === defTeam.side) { attTeam.stats.corners++; this.stop(() => this.setRestart('corner', attTeam.side, V(side * (HL - 0.4), Math.sign(b.pos.z || 1) * (HW - 0.4)))); }
      else this.stop(() => this.setRestart('goalkick', defTeam.side, V(side * (HL - 5.5), Math.sign(b.pos.z || 1) * 4)));
    }
  }
  stop(fn, delay = 1.1) { this.pendingRestart = { at: this.stateT + delay, fn }; this.state = 'stopped'; this.ball.owner = null; this.emit('whistle', { kind: 'short' }); }
  goal(team) {
    this.state = 'goal'; this.stateT = 0; this.ball.owner = null; this.ball.pass = null; this.goalDoneSent = false;
    const scorer = this.ball.lastTouch && this.ball.lastTouch.team === team.side ? this.ball.lastTouch : team.players.filter(p => !p.isGK).sort((a, b) => a.pos.distanceTo(this.ball.pos) - b.pos.distanceTo(this.ball.pos))[0];
    const own = this.ball.lastTouch && this.ball.lastTouch.team !== team.side;
    this.lastGoal = { team: team.side, scorer, own, minute: Math.min(90, Math.ceil(this.clock)) };
    (team.goals = team.goals || []).push(this.lastGoal);
    this.celebrators = team.players.filter(p => !p.isGK).sort((a, b) => a.pos.distanceTo(scorer.pos) - b.pos.distanceTo(scorer.pos)).slice(0, 4);
    this.celebFlag = V(Math.sign(scorer.pos.x || team.dir) * HL, Math.sign(scorer.pos.z || 1) * HW * 0.85);
    this.emit('goal', { team: team.side, scorer, own });
  }
  stepCelebration(dt) {
    if (this.state === 'goal') {
      for (const p of this.players) {
        if (this.celebrators.includes(p)) {
          const i = this.celebrators.indexOf(p), target = this.celebFlag.clone().add(V(-Math.sign(this.celebFlag.x) * i * 1.4, -Math.sign(this.celebFlag.z) * i * 0.9));
          steer(p, target, true, null); if (p.state === 'normal') p.setState('celebrate');
          if (p.state === 'celebrate' && p.pos.distanceTo(target) < 1.5) { p.wantVel.set(0, 0, 0); p.wantFace = Math.atan2(-this.celebFlag.x, -this.celebFlag.z); }
        } else { const a = anchor(this, this.teams[p.team], p, 'loose'); steer(p, a, false, null); if (p.wantVel.length() > 2) p.wantVel.setLength(2); }
      }
      if (this.stateT > 5.2 && !this.goalDoneSent) { this.goalDoneSent = true; this.emit('goalDone'); }
    }
  }
  afterGoal() {
    for (const p of this.players) if (p.state === 'celebrate') p.setState('normal');
    this.kickoff(1 - this.lastGoal.team);
  }
  halfTime() { this.state = 'halftime'; this.stateT = 0; this.emit('whistle', { kind: 'end' }); this.emit('halftime'); }
  secondHalf() {
    this.half = 2; this.clock = 45; this.added = rnd(2, 4);
    for (const t of this.teams) t.dir *= -1;
    this.kickoff(1);
  }
  fullTime() { this.state = 'fulltime'; this.stateT = 0; this.emit('whistle', { kind: 'final' }); this.emit('fulltime'); }

  postStep() {
    if (this.pendingRestart && this.stateT >= this.pendingRestart.at) { const fn = this.pendingRestart.fn; this.pendingRestart = null; fn(); }
    if (this.state === 'stopped') { for (const p of this.players) p.wantVel.multiplyScalar(0.9); }
  }

  // ------------------------------------------------------------------ user control
  setControlled(p) { if (this.controlled === p) return; this.controlled = p; this.emit('control', { p }); }
  setControlledDefault(pref) {
    const t = this.userTeam; this.setControlled(pref && pref.team === this.userSide ? pref : [...t.players].filter(p => !p.isGK).sort((a, b) => a.pos.distanceTo(this.ball.pos) - b.pos.distanceTo(this.ball.pos))[0]);
  }
  switchPlayer() {
    const t = this.userTeam, b = this.ball;
    const cands = t.players.filter(p => p !== this.controlled && !p.isGK && p.state !== 'down');
    const goal = ownGoal(t);
    cands.sort((a, c) => (a.pos.distanceTo(b.pos) - (a.pos.distanceTo(goal) < b.pos.distanceTo(goal) ? 3 : 0)) - (c.pos.distanceTo(b.pos) - (c.pos.distanceTo(goal) < b.pos.distanceTo(goal) ? 3 : 0)));
    if (cands[0]) this.setControlled(cands[0]);
  }
  userControl(dt, inp) {
    if (this.autoplay) return;
    const b = this.ball, team = this.userTeam;
    let p = this.controlled;
    if (!p) { this.setControlledDefault(); p = this.controlled; }
    const mv = inp.move; // world-space Vector3 (x,z), length 0..1
    this.userIdle = mv.lengthSq() < 0.02;
    team.callPress = inp.press;
    // auto switch while defending if far from the ball and idle
    if (b.owner && b.owner.team !== this.userSide && p.pos.distanceTo(b.pos) > 22 && this.userIdle) this.switchPlayer();
    if (inp.switch && (!b.owner || b.owner.team !== this.userSide)) { this.switchPlayer(); p = this.controlled; }
    if (this.state === 'restart') {
      const r = this.restart;
      if (r.team === this.userSide && r.t > 0.6 && p === r.taker) {
        const dir = mv.lengthSq() > 0.05 ? mv.clone().normalize() : (r.type === 'throwin' ? V(0, -Math.sign(r.spot.z)) : goalOf(team).sub(p.pos).setY(0).normalize());
        p.wantFace = Math.atan2(dir.x, dir.z);
        if (r.type === 'throwin') { if (inp.passP || inp.throughP || inp.lobP) { this.throwIn(p, this.pickTarget(p, dir, 26)); } return; }
        if (inp.passP) { this.state = 'play'; this.pass(p, this.pickTarget(p, dir, 60), 'ground'); }
        else if (inp.throughP) { this.state = 'play'; const m = this.pickTarget(p, dir, 60); this.pass(p, m, 'through', m ? m.pos.clone().add(dir.clone().multiplyScalar(8)) : null); }
        else if (inp.lobR) { this.state = 'play'; this.userLob(p, dir, inp.lobPower); }
        else if (inp.shootR) { this.state = 'play'; this.userShoot(p, mv, inp.shootPower, inp.finesse); }
      }
      return;
    }
    if (p.state === 'hold') { // user keeper with the ball
      const dir = mv.lengthSq() > 0.05 ? mv.clone().normalize() : goalOf(team).sub(p.pos).setY(0).normalize();
      p.wantFace = Math.atan2(dir.x, dir.z);
      if (inp.passP) { p.holding = false; p.setState('normal'); this.throwIn(p, this.pickTarget(p, dir, 35), true); }
      else if (inp.lobR || inp.shootR) { p.holding = false; p.setState('normal'); this.pass(p, null, 'lob', p.pos.clone().addScaledVector(dir, 45)); }
      return;
    }
    const hasBall = b.owner === p;
    p.sprint = inp.sprint;
    const vmax = p.maxSpeed(hasBall);
    // receiving: if idle, run onto the ball automatically
    if (!hasBall && this.userIdle && b.pass && b.pass.to === p && !b.owner) {
      const it = intercept(p, this.path, { react: 0.05 }); steer(p, it.p, false, null);
    } else if (inp.jockey && !hasBall && b.owner) {
      p.wantVel.copy(mv).multiplyScalar(3.6); p.wantFace = Math.atan2(b.pos.x - p.pos.x, b.pos.z - p.pos.z); p.sprint = false;
    } else if (inp.contain && !hasBall && b.owner && b.owner.team !== this.userSide) {
      const g = ownGoal(team), d = g.clone().sub(b.owner.pos).setY(0).normalize(); const tgt = b.owner.pos.clone().addScaledVector(d, 1.2); tgt.y = 0;
      steer(p, tgt, p.pos.distanceTo(tgt) > 4, Math.atan2(b.pos.x - p.pos.x, b.pos.z - p.pos.z));
    } else { p.wantVel.copy(mv).multiplyScalar(vmax); p.wantFace = null; }
    if (!p.canAct) return;
    const aimDir = mv.lengthSq() > 0.05 ? mv.clone().normalize() : p.forward();
    const near = Math.hypot(b.pos.x - p.pos.x, b.pos.z - p.pos.z);
    const ballFree = !b.owner && near < 2.2;
    if (hasBall || ballFree) {
      if (ballFree && b.pos.y > 1.3 && (inp.shootR || inp.passP)) return; // headers are automatic on contact
      if (inp.passP) { const m = this.pickTarget(p, aimDir, 55); this.pass(p, m, 'ground', null, inp.passHold); }
      else if (inp.throughP) { const m = this.pickTarget(p, aimDir, 55); this.pass(p, m, 'through', m ? m.pos.clone().add(aimDir.clone().multiplyScalar(7)).add(m.vel.clone().multiplyScalar(0.6)).setY(0) : p.pos.clone().addScaledVector(aimDir, 16)); }
      else if (inp.lobR) this.userLob(p, aimDir, inp.lobPower);
      else if (inp.shootR) this.userShoot(p, mv, inp.shootPower, inp.finesse);
    } else if (b.owner && b.owner.team !== this.userSide) {
      if (inp.passP) this.standingTackle(p);
      else if (inp.shootP) this.slideTackle(p);
    }
  }
  pickTarget(p, dir, maxD) {
    const team = this.teams[p.team]; let best = null, bs = 1e9;
    for (const m of team.players) {
      if (m === p) continue; const v = m.pos.clone().sub(p.pos).setY(0), d = v.length(); if (d > maxD || d < 3) continue;
      const a = Math.abs(angDiff(Math.atan2(dir.x, dir.z), Math.atan2(v.x, v.z))); if (a > 0.85) continue;
      const s = a * 14 + d * 0.12 - Math.min(this.openScore(team, m), 6) * 0.3; if (s < bs) { bs = s; best = m; }
    }
    return best;
  }
  userShoot(p, mv, power, finesse) {
    const team = this.teams[p.team], goal = goalOf(team);
    const toGoal = goal.clone().sub(p.pos).setY(0).normalize(), across = V(-toGoal.z, toGoal.x);
    // stick direction across the goal picks the side; more deflection = closer to the post
    const s = mv.lengthSq() > 0.05 ? clamp(mv.dot(across) * 1.5, -1, 1) : 0;
    const z = Math.abs(s) > 0.15 ? Math.sign(s) * lerp(1.4, 3.1, Math.abs(s)) * Math.sign(across.z || 1) : rnd(-2.6, 2.6);
    const y = lerp(0.3, 1.9, clamp(power - 0.25, 0, 1));
    return this.shoot(p, { z, y }, clamp(power, 0.2, 1), finesse);
  }
  userLob(p, dir, power) {
    const team = this.teams[p.team], goal = goalOf(team);
    const wide = prog(team, p.pos.x) > 0.74 && Math.abs(p.pos.z) > 13;
    const m = this.pickTarget(p, dir, 60);
    if (wide && (!m || Math.abs(m.pos.x - goal.x) > 20)) return this.pass(p, null, 'cross', V(goal.x - team.dir * lerp(5, 12, power), rnd(-4, 4)));
    if (m) return this.pass(p, m, 'lob', m.pos.clone().add(m.vel.clone().multiplyScalar(0.9)).setY(0));
    return this.pass(p, null, 'lob', p.pos.clone().addScaledVector(dir, lerp(18, 50, power)));
  }
}

function gauss() { return (Math.random() + Math.random() + Math.random() - 1.5) / 0.5; }
void FORMATIONS; void solveLob; void fromProg; void inOwnBox;
