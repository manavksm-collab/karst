// In-match HUD (DOM): scorebug, clock, player indicator + name, power bar,
// radar, banners, goal lower-third, replay tag, stats panels.
import * as THREE from 'three';
import { PITCH } from './config.js';

const $ = (s, r = document) => r.querySelector(s);
const fmt = m => { const mm = Math.floor(m), ss = Math.floor((m - mm) * 60); return `${String(mm).padStart(2, '0')}:${String(ss).padStart(2, '0')}`; };

export class Hud {
  constructor(root) {
    this.root = root; this.el = $('#hud', root);
    this.bug = $('#bug', root); this.ind = $('#indicator', root); this.power = $('#power', root); this.radar = $('#radar', root);
    this.banner = $('#banner', root); this.lower = $('#lower', root); this.replayTag = $('#replaytag', root); this.nameplate = $('#nameplate', root);
    this.rctx = this.radar.getContext('2d'); this.bannerT = 0; this.lowerT = 0; this.v = new THREE.Vector3();
  }
  show(on) { this.el.hidden = !on; }
  setTeams(m) {
    const [a, b] = m.teams;
    this.bug.innerHTML = `<span class="tm" style="--c:${a.kit.shirt}">${a.def.short}</span><b id="sa">0</b><i>-</i><b id="sb">0</b><span class="tm" style="--c:${b.kit.shirt}">${b.def.short}</span><span id="clock">00:00</span>`;
    this.ind.style.setProperty('--c', '#ffd23f');
  }
  update(m, camera, inp, renderer, dt = 1 / 60, replaying = false) {
    $('#sa', this.bug).textContent = m.teams[0].score; $('#sb', this.bug).textContent = m.teams[1].score;
    $('#clock', this.bug).textContent = fmt(Math.min(m.clock, m.half === 1 ? 45 + m.added : 90 + m.added)) + (m.clock >= (m.half === 1 ? 45 : 90) ? ' +' : '');
    // indicator above controlled player
    const p = m.controlled, W = renderer.domElement.clientWidth, H = renderer.domElement.clientHeight;
    this.ind.hidden = replaying; this.nameplate.hidden = replaying;
    if (p && p.root.visible && !replaying) {
      this.v.set(p.pos.x, 2.25, p.pos.z).project(camera);
      const x = (this.v.x * 0.5 + 0.5) * W, y = (-this.v.y * 0.5 + 0.5) * H;
      this.ind.style.transform = `translate(${x}px,${y}px)`; this.ind.hidden = this.v.z > 1;
      this.nameplate.innerHTML = `<b>${p.data.num}</b>${p.data.name.toUpperCase()}<span class="stam"><i style="width:${Math.round(p.stamina * 100)}%"></i></span>`;
      const ch = inp.charging;
      this.power.hidden = !ch; if (ch) { this.v.set(p.pos.x, 0, p.pos.z).project(camera); this.power.style.transform = `translate(${(this.v.x * 0.5 + 0.5) * W}px,${(-this.v.y * 0.5 + 0.5) * H + 14}px)`; this.power.firstElementChild.style.width = `${Math.round(ch * 100)}%`; }
    }
    this.drawRadar(m);
    if (this.bannerT > 0) { this.bannerT -= dt; if (this.bannerT <= 0) this.banner.classList.remove('on'); }
    if (this.lowerT > 0) { this.lowerT -= dt; if (this.lowerT <= 0) this.lower.classList.remove('on'); }
  }
  drawRadar(m) {
    const c = this.rctx, w = this.radar.width, h = this.radar.height, sx = w / (PITCH.L + 4), sz = h / (PITCH.W + 4);
    const X = x => (x + PITCH.halfL + 2) * sx, Z = z => (z + PITCH.halfW + 2) * sz;
    c.clearRect(0, 0, w, h); c.fillStyle = 'rgba(8,20,14,0.62)'; c.fillRect(0, 0, w, h);
    c.strokeStyle = 'rgba(255,255,255,0.35)'; c.lineWidth = 1; c.strokeRect(X(-PITCH.halfL), Z(-PITCH.halfW), PITCH.L * sx, PITCH.W * sz);
    c.beginPath(); c.moveTo(X(0), Z(-PITCH.halfW)); c.lineTo(X(0), Z(PITCH.halfW)); c.stroke(); c.beginPath(); c.arc(X(0), Z(0), 9.15 * sx, 0, 7); c.stroke();
    for (const s of [-1, 1]) c.strokeRect(s > 0 ? X(PITCH.halfL - 16.5) : X(-PITCH.halfL), Z(-20.16), 16.5 * sx, 40.32 * sz);
    for (const t of m.teams) for (const p of t.players) {
      c.fillStyle = t.side === m.userSide ? '#ffd23f' : '#ff4d5a'; if (p.isGK) c.fillStyle = t.side === m.userSide ? '#fff0a0' : '#ff9aa2';
      c.beginPath(); c.arc(X(p.pos.x), Z(p.pos.z), p === m.controlled ? 4 : 2.6, 0, 7); c.fill();
      if (p === m.controlled) { c.strokeStyle = '#fff'; c.lineWidth = 1.5; c.stroke(); }
    }
    c.fillStyle = '#fff'; c.beginPath(); c.arc(X(m.ball.pos.x), Z(m.ball.pos.z), 2.4, 0, 7); c.fill();
  }
  flash(text, sub = '', dur = 2.2, kind = '') {
    this.banner.className = 'on ' + kind; this.banner.innerHTML = `<div>${text}</div>${sub ? `<small>${sub}</small>` : ''}`; this.bannerT = dur;
  }
  scorer(team, goal) {
    const p = goal.scorer;
    this.lower.innerHTML = `<span class="chip" style="--c:${team.kit.shirt}">${team.def.short}</span><b>${p.data.num}</b><span class="nm">${p.data.first} ${p.data.name}</span><span class="min">${goal.minute}'${goal.own ? ' (OG)' : ''}</span>`;
    this.lower.classList.add('on'); this.lowerT = 6;
  }
  replay(on) { this.replayTag.hidden = !on; if (on) { this.bannerT = 0; this.banner.classList.remove('on'); } }
  statsTable(m, title) {
    const [a, b] = m.teams, tot = a.stats.poss + b.stats.poss || 1;
    const scorers = t => (t.goals || []).map(g => `${g.scorer.data.name} ${g.minute}'${g.own ? ' (OG)' : ''}`).join(', ') || '&nbsp;';
    const row = (k, x, y) => `<tr><td>${x}</td><th>${k}</th><td>${y}</td></tr>`;
    return `<h2>${title}</h2>
      <div class="final"><span class="chip big" style="--c:${a.kit.shirt}">${a.def.short}</span><b>${a.score} - ${b.score}</b><span class="chip big" style="--c:${b.kit.shirt}">${b.def.short}</span></div>
      <div class="scorers"><span>${scorers(a)}</span><span>${scorers(b)}</span></div>
      <table>${row('Possession', Math.round(a.stats.poss / tot * 100) + '%', Math.round(b.stats.poss / tot * 100) + '%')}
      ${row('Shots', a.stats.shots, b.stats.shots)}${row('On target', a.stats.onTarget, b.stats.onTarget)}
      ${row('Passes', a.stats.passes, b.stats.passes)}${row('Pass accuracy', pct(a), pct(b))}
      ${row('Corners', a.stats.corners, b.stats.corners)}${row('Fouls', a.stats.fouls, b.stats.fouls)}${row('Offsides', a.stats.offsides, b.stats.offsides)}</table>`;
  }
}
const pct = t => t.stats.passes ? Math.round(Math.min(1, t.stats.passOk / t.stats.passes) * 100) + '%' : '-';
