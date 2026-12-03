// Team and player AI: formation shape, support/runs, pressing and marking,
// ball-carrier decisions and goalkeeping.
import * as THREE from 'three';
import { PITCH, GOAL, BOX, clamp, lerp, rnd } from './config.js';

const V = (x = 0, z = 0) => new THREE.Vector3(x, 0, z);
const L = PITCH.L, HL = PITCH.halfL, HW = PITCH.halfW;

export const prog = (team, x) => (x * team.dir + HL) / L;               // 0 own goal .. 1 opponent goal
export const fromProg = (team, p) => team.dir * (-HL + p * L);
export const goalOf = (team) => V(team.dir * HL, 0);                    // goal this team attacks
export const ownGoal = (team) => V(-team.dir * HL, 0);

// earliest time player can reach the ball path; returns {t, p}
export function intercept(player, path, { maxH = 1.7, react = 0.12, speed = null } = {}) {
  const s = (speed || player.maxSpeed(false)) * 0.94;
  for (const smp of path) {
    if (smp.p.y > maxH) continue;
    const d = Math.hypot(smp.p.x - player.pos.x, smp.p.z - player.pos.z) - 0.5;
    if (d / s + react <= smp.t) return { t: smp.t, p: smp.p };
  }
  const last = path[path.length - 1]; return { t: last.t + 2, p: last.p };
}

// second-last defender line (in attacking team's progress units)
export function offsideLine(match, attTeam) {
  const def = match.teams[1 - attTeam.side];
  const ps = def.players.map(p => prog(attTeam, p.pos.x)).sort((a, b) => b - a);
  return Math.max(0.5, ps[1] ?? 0.5);
}

// ------------------------------------------------------------------ shape
export function anchor(match, team, p, phase) {
  const ball = match.ball, f = p.data, bp = prog(team, ball.pos.x), bz = clamp(ball.pos.z * team.dir / HW, -1, 1);
  const shift = (bp - 0.5);
  let x = f.x, z = f.z;
  if (p.isGK) {
    x = 0.015 + Math.max(0, bp - 0.55) * 0.16;
    return V(fromProg(team, x), clamp(ball.pos.z * 0.12, -2.5, 2.5));
  }
  const def = /B$|CB/.test(f.role), att = /ST|W$|AM/.test(f.role);
  if (phase === 'att') {
    x = f.x * 0.92 + 0.07 + shift * 0.95 + (def && f.role !== 'CB' ? 0.1 : 0) + (att ? 0.04 : 0);
    if (f.role === 'CB') x = Math.min(x, 0.52);
    z = f.z * 1.02 + bz * 0.12;
  } else if (phase === 'def') {
    x = f.x * 0.82 + shift * 0.9 - 0.03;
    if (att) x += 0.05;
    z = f.z * 0.72 + bz * 0.3;
  } else { x = f.x * 0.88 + shift * 0.92; z = f.z * 0.86 + bz * 0.2; }
  x = clamp(x, 0.05, 0.93);
  if (phase !== 'def' && !p.isGK && !def) x = Math.min(x, offsideLine(match, team) - 0.006);
  return V(fromProg(team, x), clamp(team.dir * z * HW, -HW + 1.5, HW - 1.5));
}

function openness(match, team, pos) {
  let m = 99; for (const o of match.teams[1 - team.side].players) { const d = Math.hypot(o.pos.x - pos.x, o.pos.z - pos.z); if (d < m) m = d; } return m;
}
// how safe is a ground pass from a to b (opponents' ability to reach the lane)
function laneSafety(match, team, a, b, ballSpeed = 18) {
  const ab = b.clone().sub(a), len = ab.length(); ab.divideScalar(len || 1);
  let worst = 9;
  for (const o of match.teams[1 - team.side].players) {
    const ap = o.pos.clone().sub(a), t = clamp(ap.dot(ab), 0, len), cl = a.clone().addScaledVector(ab, t);
    const d = Math.hypot(o.pos.x - cl.x, o.pos.z - cl.z), time = t / ballSpeed + 0.15;
    const margin = d - time * (o.isGK ? 4 : 6.5);
    worst = Math.min(worst, margin);
  }
  return worst;
}

// ------------------------------------------------------------------ team tick
export function teamThink(match, team, dt) {
  const ball = match.ball, owner = ball.owner;
  const phase = owner ? (owner.team === team ? 'att' : 'def') : 'loose';
  const opp = match.teams[1 - team.side], diff = match.diffFor(team);
  const path = match.path;
  const roles = new Map();

  if (phase === 'loose' || match.passInFlight(team) || match.passInFlight(opp)) {
    // chasers: best interceptor per team (receiver gets priority)
    let best = null;
    for (const p of team.players) { if (!p.canAct && p.state !== 'kick') continue; const it = intercept(p, path, { react: p.isGK ? 0.2 : 0.12, maxH: p.isGK && inOwnBox(team, p.pos) ? 2.4 : 1.7 }); p._it = it; if (!best || it.t < best.it.t) best = { p, it }; }
    const recv = ball.pass && ball.pass.team === team.side ? ball.pass.to : null;
    if (recv && recv._it) roles.set(recv, { type: 'chase', it: recv._it });
    else if (best) roles.set(best.p, { type: 'chase', it: best.it });
  }
  if (phase === 'def' && owner) {
    const cand = team.players.filter(p => !p.isGK && p.canAct).map(p => ({ p, d: p.pos.distanceTo(owner.pos) })).sort((a, b) => a.d - b.d);
    if (cand[0] && !roles.size) roles.set(cand[0].p, { type: 'press' });
    if (cand[1] && (diff.pressing > 0.6 || team.callPress)) roles.set(cand[1].p, { type: team.callPress ? 'press2' : 'cover' });
  }
  if (phase === 'att' && owner) {
    const mates = team.players.filter(p => p !== owner && !p.isGK && p.canAct).map(p => ({ p, d: p.pos.distanceTo(owner.pos) })).sort((a, b) => a.d - b.d);
    mates.slice(0, 2).forEach(({ p }) => roles.set(p, { type: 'support' }));
    const op = prog(team, owner.pos.x);
    if (op > 0.32 && op < 0.86) for (const { p } of mates) {
      if (/ST|W$|AM/.test(p.data.role) && !roles.has(p) && (p.runT > 0 || Math.random() < dt * 0.5)) { p.runT = p.runT > 0 ? p.runT - dt : 2.2; roles.set(p, { type: 'run' }); }
    }
  }
  // markers (defending)
  const marked = new Set();
  for (const p of team.players) {
    if (p === owner || (match.isUser(p) && !match.userIdle)) continue;
    if (!p.canAct && p.state !== 'hold') { p.wantVel.set(0, 0, 0); continue; }
    if (p.state === 'hold') continue;
    const role = roles.get(p);
    let target = anchor(match, team, p, phase), sprint = false, face = null;
    if (role?.type === 'chase') { target = role.it.p.clone(); target.y = 0; sprint = true; }
    else if (role?.type === 'press' || role?.type === 'press2') {
      const g = ownGoal(team), d = g.clone().sub(owner.pos).setY(0).normalize();
      target = owner.pos.clone().addScaledVector(d, role.type === 'press' ? 1.1 : 2.2).add(owner.vel.clone().multiplyScalar(0.25)); target.y = 0;
      sprint = p.pos.distanceTo(owner.pos) > 4; face = Math.atan2(owner.pos.x - p.pos.x, owner.pos.z - p.pos.z);
      if (role.type === 'press') aiTackle(match, p, owner, diff, dt);
    } else if (role?.type === 'cover') {
      const threat = opp.players.filter(o => o !== owner && !o.isGK).sort((a, b) => prog(opp, b.pos.x) - prog(opp, a.pos.x))[0];
      target = threat ? owner.pos.clone().lerp(threat.pos, 0.45) : target;
    } else if (role?.type === 'support') {
      target = supportSpot(match, team, p, owner, target);
    } else if (role?.type === 'run') {
      const line = offsideLine(match, team);
      target = V(fromProg(team, Math.min(0.97, line + 0.1)), clamp(p.pos.z * 0.8, -HW + 3, HW - 3)); sprint = true;
    } else if (phase === 'def' && !p.isGK) {
      // goal-side marking of the nearest unmarked attacker to my zone
      let m = null, md = 13;
      for (const o of opp.players) { if (o.isGK || o === owner || marked.has(o)) continue; const d = o.pos.distanceTo(target); if (d < md) { md = d; m = o; } }
      if (m) { marked.add(m); const g = ownGoal(team), toG = g.clone().sub(m.pos).setY(0).normalize(); target = m.pos.clone().addScaledVector(toG, 1.8).lerp(target, 0.3); }
    }
    if (p.isGK) { gkThink(match, team, p, dt); continue; }
    steer(p, target, sprint, face, diff);
  }
}

function inOwnBox(team, pos) { const gx = -team.dir * HL; return Math.abs(pos.x - gx) < BOX.depth && Math.abs(pos.z) < BOX.halfW; }
export { inOwnBox };

export function steer(p, target, sprint, face, diff) {
  const dx = target.x - p.pos.x, dz = target.z - p.pos.z, d = Math.hypot(dx, dz);
  p.sprint = sprint || d > 9;
  const vmax = p.maxSpeed(false) * (diff?.speed || 1);
  const s = d < 0.4 ? 0 : Math.min(vmax, d * 1.6 + 0.2);
  p.wantVel.set(d > 1e-3 ? dx / d * s : 0, 0, d > 1e-3 ? dz / d * s : 0);
  p.wantFace = face;
}

function supportSpot(match, team, p, owner, fallback) {
  const fwd = team.dir, best = { s: -1e9, v: fallback };
  for (const ang of [-1.1, -0.6, -0.25, 0.25, 0.6, 1.1, 2.4, -2.4]) for (const dist of [11, 16]) {
    const v = V(owner.pos.x + Math.cos(ang) * dist * fwd, owner.pos.z + Math.sin(ang) * dist);
    if (Math.abs(v.z) > HW - 2 || Math.abs(v.x) > HL - 2) continue;
    if (prog(team, v.x) > offsideLine(match, team) - 0.005) continue;
    const s = Math.min(openness(match, team, v), 8) * 0.6 + Math.cos(ang) * 1.4 - v.distanceTo(fallback) * 0.08 - v.distanceTo(p.pos) * 0.05 + Math.min(laneSafety(match, team, owner.pos, v), 3);
    if (s > best.s) { best.s = s; best.v = v; }
  }
  return best.v;
}

function aiTackle(match, p, owner, diff, dt) {
  if (match.isUser(p) || !p.canAct || p.cooldown > 0) return;
  const d = p.pos.distanceTo(owner.pos);
  if (d < 1.5 && Math.random() < dt * (1.2 + diff.tackle * 2.5)) match.standingTackle(p);
  else if (d < 3.2 && d > 1.6 && p.speed > 4 && Math.random() < dt * 0.25 * diff.tackle && match.ball.owner === owner) match.slideTackle(p);
}

// ------------------------------------------------------------------ ball carrier
export function carrierThink(match, p, dt) {
  const team = match.teams[p.team], diff = match.diffFor(team), ball = match.ball;
  p.thinkT = (p.thinkT || 0) - dt;
  const goal = goalOf(team), toGoal = goal.clone().sub(p.pos).setY(0), dGoal = toGoal.length();
  // default: dribble toward goal, steering away from the nearest opponent ahead
  let dir = toGoal.clone().normalize();
  let nearest = null, nd = 99;
  for (const o of match.teams[1 - team.side].players) { const d = o.pos.distanceTo(p.pos); if (d < nd) { nd = d; nearest = o; } }
  if (nearest && nd < 6) {
    const away = p.pos.clone().sub(nearest.pos).setY(0).normalize(), ahead = away.dot(dir) < 0.2;
    if (ahead) dir.addScaledVector(away, 0.9 * (6 - nd) / 6).normalize();
  }
  // keep inside the pitch
  if (Math.abs(p.pos.z) > HW - 4) dir.z -= Math.sign(p.pos.z) * 0.8;
  dir.normalize();
  p.sprint = nd > 5 && p.stamina > 0.25 && prog(team, p.pos.x) < 0.88;
  const v = p.maxSpeed(true) * (diff.speed || 1) * (nd < 2.5 ? 0.75 : 1);
  p.wantVel.copy(dir).multiplyScalar(v); p.wantFace = null;
  if (p.thinkT > 0 || !p.canAct || match.state !== 'play') return;
  p.thinkT = 0.18 + diff.react * 0.5 + Math.random() * 0.15;
  // keep the ball a moment after receiving unless pressed
  p.heldFor = (p.heldFor || 0);
  if (match.ball.owner === p && p.gotBallAt != null && performance.now() - p.gotBallAt < 420 && nd > 3) return;
  // space ahead: nearest opponent inside a forward cone
  let space = 30; const fdir = toGoal.clone().normalize();
  for (const o of match.teams[1 - team.side].players) { const r = o.pos.clone().sub(p.pos).setY(0), along = r.dot(fdir); if (along > 0 && along < 30) { const lat = Math.abs(r.x * fdir.z - r.z * fdir.x); if (lat < along * 0.6 + 1.5) space = Math.min(space, along); } }

  const opts = [];
  // shoot
  if (dGoal < 30) {
    const ang = Math.abs(Math.atan2(p.pos.z, Math.abs(goal.x - p.pos.x)));
    let blockers = 0;
    for (const o of match.teams[1 - team.side].players) { if (o.isGK) continue; const ap = o.pos.clone().sub(p.pos), t = ap.dot(toGoal.clone().normalize()); if (t > 0 && t < dGoal) { const lat = ap.clone().addScaledVector(toGoal.clone().normalize(), -t).length(); if (lat < 1.4 + t * 0.08) blockers++; } }
    const val = (1.25 - dGoal / 26) * (1 - ang * 0.8) * (blockers ? 0.45 / blockers : 1) * (0.6 + p.data.shoot / 250) + (dGoal < 13 ? 0.35 : 0);
    opts.push({ type: 'shoot', v: val });
  }
  // passes
  for (const m of team.players) {
    if (m === p || m.isGK && prog(team, p.pos.x) > 0.35) continue;
    const d = m.pos.distanceTo(p.pos); if (d < 5 || d > 42) continue;
    const gain = prog(team, m.pos.x) - prog(team, p.pos.x), open = Math.min(openness(match, team, m.pos), 9), lane = laneSafety(match, team, p.pos, m.pos);
    const offside = prog(team, m.pos.x) > offsideLine(match, team) && prog(team, m.pos.x) > prog(team, p.pos.x);
    if (offside) continue;
    let val = gain * 4.2 + open * 0.06 + Math.min(lane, 2.5) * 0.2 - (d > 32 ? 0.2 : 0) - (lane < 0.3 ? 1.2 : 0);
    if (gain < -0.03 && nd > 4) val -= 0.35; // don't recycle backwards without pressure
    if (nd < 2.2) val += 0.25; // under pressure: release the ball
    opts.push({ type: 'pass', to: m, v: val });
    // through ball into space for a runner
    if (m.runT > 0 || /ST|W$/.test(m.data.role)) {
      const tgt = m.pos.clone().add(V(team.dir * 9, 0)).add(m.vel.clone().multiplyScalar(0.6)); tgt.y = 0;
      if (Math.abs(tgt.x) < HL - 2) {
        const tl = laneSafety(match, team, p.pos, tgt, 20), tgain = prog(team, tgt.x) - prog(team, p.pos.x);
        if (prog(team, m.pos.x) <= offsideLine(match, team)) opts.push({ type: 'through', to: m, at: tgt, v: tgain * 3.0 + Math.min(tl, 2) * 0.3 - 0.15 });
      }
    }
  }
  // cross from wide in the final third
  if (prog(team, p.pos.x) > 0.8 && Math.abs(p.pos.z) > 15) {
    const tgt = V(goal.x - team.dir * rnd(5, 11), rnd(-5, 5));
    const inBox = team.players.filter(m => m !== p && Math.abs(m.pos.x - goal.x) < 18 && Math.abs(m.pos.z) < 14).length;
    opts.push({ type: 'cross', at: tgt, v: 0.55 + inBox * 0.12 });
  }
  // long diagonal / switch from deep to a forward
  if (prog(team, p.pos.x) < 0.45) for (const m of team.players) {
    if (m === p || m.isGK) continue; const d = m.pos.distanceTo(p.pos); if (d < 24 || d > 50) continue;
    const gain = prog(team, m.pos.x) - prog(team, p.pos.x); if (gain < 0.15 || prog(team, m.pos.x) > offsideLine(match, team)) continue;
    const land = m.pos.clone().add(m.vel.clone().multiplyScalar(1.1)); land.y = 0;
    opts.push({ type: 'long', to: m, at: land, v: gain * 2.6 + Math.min(openness(match, team, land), 8) * 0.05 - 0.1 });
  }
  // keep dribbling (more attractive with space ahead)
  opts.push({ type: 'dribble', v: (space > 14 ? 0.72 : space > 7 ? 0.45 : nd > 4 ? 0.25 : 0.05) + (prog(team, p.pos.x) < 0.75 ? 0.08 : 0) });
  const noise = 0.08 + diff.react * 0.25;
  for (const o of opts) o.v += (Math.random() - 0.5) * noise;
  opts.sort((a, b) => b.v - a.v);
  const o = opts[0];
  if (o.type === 'shoot') {
    const gk = match.teams[1 - team.side].players.find(q => q.isGK);
    const side = gk && gk.pos.z > 0 ? -1 : 1;
    match.shoot(p, { z: side * rnd(1.6, 3.1), y: rnd(0.25, 1.9) }, clamp(0.55 + dGoal / 60 + rnd(-0.1, 0.15), 0.45, 0.95), Math.random() < 0.25 && dGoal < 24);
  } else if (o.type === 'pass') match.pass(p, o.to, 'ground');
  else if (o.type === 'through') match.pass(p, o.to, 'through', o.at);
  else if (o.type === 'cross') match.pass(p, null, 'cross', o.at);
  else if (o.type === 'long') match.pass(p, o.to, 'lob', o.at);
}

// ------------------------------------------------------------------ goalkeeper
export function gkThink(match, team, gk, dt) {
  const ball = match.ball, diff = match.diffFor(team), gx = -team.dir * HL;
  if (gk.state === 'hold') return;
  if (!gk.canAct) { if (gk.state !== 'dive') gk.wantVel.set(0, 0, 0); return; }
  // shot reading
  const v = ball.vel, toward = (v.x * -team.dir) > 6 && !ball.owner;
  if (toward && !gk.saveDecided) {
    const tx = (gx + team.dir * 0.3 - ball.pos.x) / v.x;
    if (tx > 0 && tx < 1.4) {
      const path = match.path; let hit = null;
      for (const s of path) if ((s.p.x - gx) * team.dir < 0.4) { hit = s; break; }
      if (hit && Math.abs(hit.p.z) < GOAL.halfW + 0.6 && hit.p.y < GOAL.H + 0.5) {
        gk.saveDecided = true; gk.reactT = 0.08 + (1 - diff.gk) * 0.25 * (1 - gk.data.keeping / 120);
        gk.saveTarget = hit; return;
      }
    }
  }
  if (gk.saveDecided && gk.saveTarget) {
    gk.reactT -= dt;
    if (gk.reactT <= 0) {
      const h = gk.saveTarget, lat = h.p.z - gk.pos.z, t = Math.max(0.12, h.t - (match.path === null ? 0 : 0));
      const reach = Math.abs(lat), spd = ball.speed;
      const skill = (gk.data.keeping / 100) * diff.gk;
      let pSave = clamp(1.25 * skill - reach / 5.2 * (spd / 26) - Math.max(0, h.p.y - 1.8) * 0.3 - (spd > 28 ? 0.15 : 0), 0.05, 0.96);
      if (reach < 0.9 && h.p.y < 1.9) pSave = Math.min(0.97, pSave + 0.3);
      gk.saveWill = Math.random() < pSave;
      if (reach > 0.8) { gk.dive(-Math.sign(lat) * team.dir, clamp(h.p.y / 2.4, 0, 1)); gk.vel.set(0, 0, Math.sign(lat) * Math.min(6.5, reach / Math.max(0.25, t) + 1)); gk.vel.x = 0; }
      gk.saveTarget = null; gk.saveWindow = 1.2;
    }
    return;
  }
  if (gk.saveWindow > 0) { gk.saveWindow -= dt; if (gk.saveWindow <= 0) gk.saveDecided = false; }
  // positioning: on the bisector between ball and goal
  const g = V(gx, 0), bpos = ball.pos.clone().setY(0), d = bpos.distanceTo(g);
  const out = clamp(d * 0.12, 0.8, 5.5);
  let target = g.clone().add(bpos.clone().sub(g).normalize().multiplyScalar(out));
  // claim loose balls / through balls inside the box
  if (!ball.owner && match.path) {
    const it = intercept(gk, match.path, { maxH: 2.4, react: 0.15 });
    const p = it.p, inBox = Math.abs(p.x - gx) < BOX.depth - 1 && Math.abs(p.z) < BOX.halfW - 1;
    let oppFirst = 99; for (const o of match.teams[1 - team.side].players) { const ot = intercept(o, match.path, { react: 0.12 }).t; if (ot < oppFirst) oppFirst = ot; }
    if (inBox && it.t < oppFirst + 0.2 && it.t < 2.5) target = p.clone().setY(0);
  }
  // rush out at a 1v1
  if (ball.owner && ball.owner.team !== team.side && d < 16 && Math.abs(ball.pos.z) < 14) target = g.clone().lerp(bpos, 0.55);
  steer(gk, target, target.distanceTo(gk.pos) > 3, Math.atan2(ball.pos.x - gk.pos.x, ball.pos.z - gk.pos.z), diff);
}
