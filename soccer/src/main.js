// Boot, menus, renderer and the main loop.
import * as THREE from 'three';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { AnimLib } from './anim.js';
import { Rig } from './player-model.js';
import { buildStadium } from './stadium.js';
import { Match } from './match.js';
import { GameCamera } from './camera.js';
import { Input } from './input.js';
import { Hud } from './hud.js';
import { Audio } from './audio.js';
import { Replay } from './replay.js';
import { TEAMS } from './teams.js';
import { DIFFICULTY, PITCH } from './config.js';

const $ = s => document.querySelector(s);
const app = $('#app');
const STEP = 1 / 120;

// ------------------------------------------------------------------ renderer
const renderer = new THREE.WebGLRenderer({ antialias: true, powerPreference: 'high-performance' });
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
renderer.shadowMap.enabled = true; renderer.shadowMap.type = THREE.PCFSoftShadowMap;
renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.outputColorSpace = THREE.SRGBColorSpace;
app.prepend(renderer.domElement);
const camera = new THREE.PerspectiveCamera(27, 1, 0.5, 1500);
let scene, composer, bloom, stadium;
function buildComposer() {
  const size = renderer.getDrawingBufferSize(new THREE.Vector2());
  const rt = new THREE.WebGLRenderTarget(size.x, size.y, { type: THREE.HalfFloatType, samples: 4 });
  composer = new EffectComposer(renderer, rt);
  composer.addPass(new RenderPass(scene, camera));
  bloom = new UnrealBloomPass(new THREE.Vector2(size.x / 2, size.y / 2), 0.32, 0.55, 0.9); if (settings.quality !== 'low') composer.addPass(bloom);
  composer.addPass(new OutputPass());
}
function resize() {
  const w = app.clientWidth, h = app.clientHeight; renderer.setSize(w, h); camera.aspect = w / h; camera.updateProjectionMatrix();
  if (composer) { composer.setSize(w, h); }
}
addEventListener('resize', resize);

// ------------------------------------------------------------------ state
const input = new Input(); input.mountTouch(app);
const hud = new Hud(app);
const audio = new Audio();
const gcam = new GameCamera(camera);
let lib, rig, match = null, replay = null, phase = 'menu', acc = 0, replayIdx = 0, replayEnd = 0, menuT = 0;
const settings = { home: 0, away: 1, difficulty: 'pro', minutes: 6, night: true, camera: 'broadcast', quality: (devicePixelRatio > 1.5 || innerWidth < 800) ? 'medium' : 'high' };
try { Object.assign(settings, JSON.parse(localStorage.getItem('touchline-settings') || '{}')); } catch { }
const save = () => { try { localStorage.setItem('touchline-settings', JSON.stringify(settings)); } catch { } };

function newScene(night, homeColor, awayColor) {
  scene = new THREE.Scene();
  const q = settings.quality; renderer.setPixelRatio(Math.min(devicePixelRatio, q === 'high' ? 2 : q === 'medium' ? 1.3 : 1));
  stadium = buildStadium(scene, { night, homeColor, awayColor, quality: q });
  renderer.toneMappingExposure = night ? 1.0 : 0.92;
  buildComposer(); resize();
}

// ------------------------------------------------------------------ menus
const screens = ['#title', '#setup', '#pause', '#panel', '#loading', '#controls'];
let controlsFrom = '#title';
function screen(id) {
  for (const s of screens) $(s).hidden = s !== id; document.body.dataset.screen = id || 'game';
  if (id && id !== '#loading') setTimeout(() => { const f = $(id).querySelector('button.primary') || $(id).querySelector('button'); f && f.focus({ preventScroll: true }); }, 0);
}
// keyboard / gamepad menu navigation: arrows move focus, Enter/A activates
function menuNav(dir) {
  const id = screens.find(s => !$(s).hidden); if (!id) return;
  const items = [...$(id).querySelectorAll('button')].filter(b => b.offsetParent);
  const i = items.indexOf(document.activeElement);
  const next = items[(i + dir + items.length) % items.length]; next && next.focus({ preventScroll: true });
}
addEventListener('keydown', e => {
  if (phase === 'play' || phase === 'replay') return;
  if (e.code === 'ArrowDown' || e.code === 'ArrowRight' || e.code === 'KeyS' || e.code === 'KeyD') { menuNav(1); e.preventDefault(); }
  if (e.code === 'ArrowUp' || e.code === 'ArrowLeft' || e.code === 'KeyW' || e.code === 'KeyA') { menuNav(-1); e.preventDefault(); }
});
function renderSetup() {
  const h = TEAMS[settings.home], a = TEAMS[settings.away];
  const card = (t, kit) => `<div class="kit" style="--s:${t[kit].shirt};--a:${t[kit].alt};--sh:${t[kit].shorts}"><i></i><i></i></div><div class="tn">${t.name}</div><div class="meta"><b>${t.ovr}</b> OVR · ${t.formation}</div>`;
  $('#homeCard').innerHTML = card(h, 'home'); $('#awayCard').innerHTML = card(a, awayKitFor(h, a));
  $('#diff').textContent = DIFFICULTY[settings.difficulty].label; $('#len').textContent = `${settings.minutes} min`;
  $('#tod').textContent = settings.night ? 'Night' : 'Day'; $('#gfx').textContent = settings.quality[0].toUpperCase() + settings.quality.slice(1); $('#camopt').textContent = settings.camera[0].toUpperCase() + settings.camera.slice(1);
}
function awayKitFor(h, a) { // pick the away side's kit that clashes least with the home shirt
  const d = (x, y) => { const c1 = new THREE.Color(x), c2 = new THREE.Color(y); return Math.abs(c1.r - c2.r) + Math.abs(c1.g - c2.g) + Math.abs(c1.b - c2.b); };
  return d(h.home.shirt, a.home.shirt) > 0.6 ? 'home' : 'away';
}
const cycle = (key, list, dir) => { const i = list.indexOf(settings[key]); settings[key] = list[(i + dir + list.length) % list.length]; };
function setupAction(act, dir) {
  if (act === 'home') { settings.home = (settings.home + dir + TEAMS.length) % TEAMS.length; if (settings.home === settings.away) settings.home = (settings.home + dir + TEAMS.length) % TEAMS.length; }
  if (act === 'away') { settings.away = (settings.away + dir + TEAMS.length) % TEAMS.length; if (settings.home === settings.away) settings.away = (settings.away + dir + TEAMS.length) % TEAMS.length; }
  if (act === 'diff') cycle('difficulty', Object.keys(DIFFICULTY), dir);
  if (act === 'len') cycle('minutes', [4, 6, 8, 10, 12], dir);
  if (act === 'tod') settings.night = !settings.night;
  if (act === 'cam') cycle('camera', ['broadcast', 'tele', 'pro'], dir);
  if (act === 'gfx') cycle('quality', ['low', 'medium', 'high'], dir);
  save(); renderSetup();
}
document.addEventListener('click', e => {
  const b = e.target.closest('[data-act]'); if (!b) return; audio.start();
  const act = b.dataset.act, dir = +(b.dataset.dir || 1);
  if (act === 'start') return goSetup();
  if (act === 'play') return startMatch();
  if (act === 'controls') { controlsFrom = phase === 'pause' ? '#pause' : phase === 'menu' && !$('#setup').hidden ? '#setup' : '#title'; screen('#controls'); return; }
  if (act === 'back') { if (!$('#controls').hidden && controlsFrom === '#pause') return screen('#pause'); if (!$('#controls').hidden && controlsFrom === '#title') return goTitle(); return goSetup(); }
  if (act === 'title') return goTitle();
  if (act === 'resume') return resume();
  if (act === 'restart') return startMatch();
  if (act === 'secondhalf') { screen(null); hud.show(true); match.secondHalf(); phase = 'play'; return; }
  setupAction(act, dir);
});
function goTitle() { phase = 'menu'; screen('#title'); hud.show(false); }
function goSetup() { phase = 'menu'; renderSetup(); screen('#setup'); hud.show(false); }
function resume() { screen(null); hud.show(true); phase = 'play'; }

// ------------------------------------------------------------------ match lifecycle
async function startMatch() {
  screen('#loading'); hud.show(false); await new Promise(r => setTimeout(r, 30));
  const home = TEAMS[settings.home], away = TEAMS[settings.away];
  newScene(settings.night, home.home.shirt, away[awayKitFor(home, away)].shirt);
  const game = { scene, lib, rig, night: settings.night, stadium };
  match = new Match(game, { home, away, awayKit: awayKitFor(home, away), difficulty: settings.difficulty, minutes: settings.minutes });
  window.__match = match;
  replay = new Replay(match);
  gcam.mode = settings.camera; gcam.inited = false;
  hud.setTeams(match); hud.show(true); screen(null);
  hud.flash(`${home.short} <span>v</span> ${away.short}`, 'Kick off', 2.2, 'intro');
  phase = 'play'; acc = 0;
}

function handleEvents() {
  for (const e of match.events) {
    switch (e.type) {
      case 'kick': audio.kick(e.power); break;
      case 'post': audio.post(); hud.flash(e.bar ? 'OFF THE BAR!' : 'OFF THE POST!', '', 1.4, 'small'); break;
      case 'net': audio.net(); break;
      case 'touch': if (Math.random() < 0.5) audio.touch(); break;
      case 'whistle': audio.whistle(e.kind); break;
      case 'goal': {
        const t = match.teams[e.team]; audio.roar(true); hud.flash('GOAL!', '', 3.5, 'goal'); hud.scorer(t, match.lastGoal); break;
      }
      case 'goalDone': startReplay(); break;
      case 'save': audio.ooh(); hud.flash(e.parry ? 'SAVED!' : 'GREAT SAVE', '', 1.4, 'small'); break;
      case 'foul': audio.whistle('short'); audio.boo(); hud.flash(e.penalty ? 'PENALTY!' : 'FOUL', e.penalty ? '' : 'Free kick', 1.8); break;
      case 'offside': audio.whistle('short'); hud.flash('OFFSIDE', '', 1.8); break;
      case 'halftime': setTimeout(() => { phase = 'panel'; $('#panelBody').innerHTML = hud.statsTable(match, 'Half time'); $('#panelBtns').innerHTML = '<button data-act="secondhalf" class="primary">Second half</button><button data-act="title">Quit</button>'; screen('#panel'); hud.show(false); }, 1600); break;
      case 'fulltime': setTimeout(() => { phase = 'panel'; $('#panelBody').innerHTML = hud.statsTable(match, 'Full time'); $('#panelBtns').innerHTML = '<button data-act="restart" class="primary">Rematch</button><button data-act="back">New match</button>'; screen('#panel'); hud.show(false); }, 2200); break;
    }
  }
  match.events.length = 0;
}

function startReplay() {
  if (!replay.length) { match.afterGoal(); return; }
  phase = 'replay'; replayEnd = replay.length - 1; replayIdx = Math.max(0, replayEnd - 6 * 30); hud.replay(true);
}
function endReplay() { hud.replay(false); phase = 'play'; gcam.inited = false; match.afterGoal(); }

// ------------------------------------------------------------------ loop
const clock = new THREE.Clock();
let lastFrame = null;
function frame() {
  requestAnimationFrame(frame);
  const dt = Math.min(0.05, clock.getDelta());
  const inp = input.read(dt);
  if (inp.any) audio.start();
  if (phase === 'menu' || phase === 'panel') {
    menuT += dt; if (!match) menuCamera(dt);
    padNav(dt, inp);
  }
  if (phase === 'play' && match) {
    if (inp.pause) { phase = 'pause'; screen('#pause'); }
    if (inp.cam) { settings.camera = gcam.cycle(); save(); hud.flash(settings.camera.toUpperCase() + ' CAM', '', 1, 'small'); }
    const mv = gcam.toWorld(inp.x, inp.y);
    acc += dt; let first = true;
    while (acc >= STEP) {
      const sub = first ? { ...inp, move: mv } : { ...inp, move: mv, passP: false, throughP: false, lobP: false, shootP: false, shootR: false, lobR: false, switch: false };
      match.step(STEP, sub); match.postStep(); acc -= STEP; first = false;
    }
    handleEvents();
    for (const p of match.players) p.animate(dt, match.ball.pos);
    match.ball.updateVisual(dt);
    replay.record(dt);
    gcam.update(dt, match, window.__camOverride ? window.__camOverride(match) : null);
    hud.update(match, camera, inp, renderer, dt);
    audio.update(dt, match.excite);
    stadium.update(dt, match.excite + (match.state === 'goal' ? 1 : 0));
  } else if (phase === 'replay') {
    replayIdx += dt * 30 * 0.55;
    const f = replay.apply(replayIdx);
    if (f) {
      const b = new THREE.Vector3(f.b[0], f.b[1], f.b[2]), a = replayIdx * 0.012;
      gcam.update(dt, match, { pos: new THREE.Vector3(b.x + Math.sin(a) * 9 - Math.sign(b.x) * 6, 3.2, b.z + Math.cos(a) * 9 + 5), look: b.clone().setY(1), fov: 38 });
    }
    stadium.update(dt, 1); audio.update(dt, 0.8); hud.update(match, camera, inp, renderer, dt, true);
    if (replayIdx >= replayEnd || inp.skip || inp.shootP) endReplay();
  } else if (phase === 'pause') {
    if (inp.pause) resume();
  }
  composer.render();
  lastFrame = performance.now();
}
let navCool = 0;
function padNav(dt, inp) { // gamepad / stick navigation for menus
  navCool -= dt; if (!input.pad()) return;
  if (navCool <= 0 && Math.abs(inp.y) + Math.abs(inp.x) > 0.6) { menuNav(inp.y < -0.5 || inp.x > 0.5 ? 1 : -1); navCool = 0.22; }
  if (inp.passP && document.activeElement && document.activeElement.tagName === 'BUTTON') document.activeElement.click();
}
function menuCamera(dt) {
  const a = menuT * 0.05;
  camera.position.set(Math.sin(a) * 62, 18 + Math.sin(menuT * 0.1) * 4, Math.cos(a) * 44); camera.lookAt(0, 2, 0); camera.fov = 45; camera.updateProjectionMatrix();
  stadium && stadium.update(dt, 0.3);
}

// ------------------------------------------------------------------ boot
(async function boot() {
  screen('#loading');
  const json = await (await fetch(new URL('../assets/anim.json', import.meta.url))).json();
  lib = new AnimLib(json); rig = new Rig(lib);
  newScene(true, TEAMS[0].home.shirt, TEAMS[1].home.shirt);
  goTitle();
  frame();
  window.__ready = true;
})();
window.__api = {
  dbg() { return { phase, replayLen: replay && replay.length, replayIdx, replayEnd, cam: camera.position.toArray().map(v => +v.toFixed(1)) }; },
  sim(secs, opts = {}) { // fast-forward the simulation (tests / spectate)
    const inp = { move: new THREE.Vector3(), ...opts };
    for (let t = 0; t < secs; t += STEP) { match.step(STEP, inp); match.postStep(); if (!opts.replay && match.events.some(e => e.type === 'goalDone')) { match.events = match.events.filter(e => e.type !== 'goalDone'); match.afterGoal(); } }
    handleEvents(); for (const p of match.players) p.animate(Math.min(secs, 1 / 15), match.ball.pos); match.ball.updateVisual(1 / 60); replay.record(secs); gcam.inited = false; gcam.update(1 / 60, match);
  },
  startMatch: (o = {}) => { Object.assign(settings, o); return startMatch(); }, get match() { return match; }, get phase() { return phase; }, input, gcam };
void PITCH; void lastFrame;
