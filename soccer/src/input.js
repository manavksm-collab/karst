// Keyboard, gamepad and touch input -> one per-frame control state.
// Hold Shoot / Lob to charge power; release to kick.
export class Input {
  constructor() {
    this.keys = new Set(); this.prev = {}; this.cur = {}; this.holdT = { shoot: 0, lob: 0, pass: 0 };
    this.touch = { x: 0, y: 0, btn: {} };
    addEventListener('keydown', e => { if (['Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'].includes(e.code)) e.preventDefault(); this.keys.add(e.code); });
    addEventListener('keyup', e => this.keys.delete(e.code));
    addEventListener('blur', () => this.keys.clear());
    this.lastDevice = 'keyboard';
  }
  pad() { const ps = navigator.getGamepads ? navigator.getGamepads() : []; for (const p of ps) if (p && p.connected) return p; return null; }
  read(dt) {
    const k = c => this.keys.has(c), gp = this.pad(), b = i => !!(gp && gp.buttons[i] && gp.buttons[i].pressed), T = this.touch.btn;
    let x = (k('KeyD') || k('ArrowRight') ? 1 : 0) - (k('KeyA') || k('ArrowLeft') ? 1 : 0);
    let y = (k('KeyW') || k('ArrowUp') ? 1 : 0) - (k('KeyS') || k('ArrowDown') ? 1 : 0);
    if (gp) { const ax = gp.axes[0] || 0, ay = gp.axes[1] || 0; if (Math.hypot(ax, ay) > 0.18) { x = ax; y = -ay; this.lastDevice = 'pad'; } if (b(14)) x = -1; if (b(15)) x = 1; if (b(12)) y = 1; if (b(13)) y = -1; }
    if (this.touch.x || this.touch.y) { x = this.touch.x; y = this.touch.y; }
    const l = Math.hypot(x, y); if (l > 1) { x /= l; y /= l; }
    const c = {
      pass: k('KeyJ') || k('Space') || b(0) || T.pass, shoot: k('KeyK') || b(1) || T.shoot, through: k('KeyL') || b(3) || T.through,
      lob: k('KeyI') || b(2) || T.lob, sprint: k('ShiftLeft') || k('ShiftRight') || b(7) || T.sprint, sw: k('KeyQ') || b(4) || T.switch,
      jockey: k('KeyE') || b(6), finesse: k('KeyE') || k('KeyO') || b(5), press: k('KeyL') || b(3),
      pause: k('Escape') || k('KeyP') || b(9), cam: k('KeyC') || b(8), skip: k('Enter') || b(0) || T.pass,
    };
    const P = n => c[n] && !this.prev[n], Rr = n => !c[n] && this.prev[n];
    for (const n of ['shoot', 'lob', 'pass']) this.holdT[n] = c[n] ? this.holdT[n] + dt : (Rr(n) ? this.holdT[n] : 0);
    const out = {
      x, y, sprint: c.sprint, jockey: c.jockey, finesse: c.finesse, press: c.press, contain: c.pass,
      passP: P('pass'), passHold: Math.min(1, this.holdT.pass), throughP: P('through'), lobP: P('lob'), shootP: P('shoot'),
      shootR: Rr('shoot'), shootPower: Math.min(1, this.holdT.shoot / 0.9), lobR: Rr('lob'), lobPower: Math.min(1, this.holdT.lob / 0.9),
      charging: c.shoot ? Math.min(1, this.holdT.shoot / 0.9) : c.lob ? Math.min(1, this.holdT.lob / 0.9) : 0,
      switch: P('sw'), pause: P('pause'), cam: P('cam'), skip: P('skip'), any: Object.keys(c).some(n => P(n)),
    };
    if (out.shootR) this.holdT.shoot = 0; if (out.lobR) this.holdT.lob = 0;
    this.prev = c;
    return out;
  }
  // on-screen controls for touch devices
  mountTouch(root) {
    if (!('ontouchstart' in window) && !(navigator.maxTouchPoints > 0)) return;
    root.classList.add('touch');
    const stick = root.querySelector('#stick'), knob = stick.querySelector('i');
    let id = null;
    const set = e => { const r = stick.getBoundingClientRect(); let dx = (e.clientX - r.left - r.width / 2) / (r.width / 2), dy = (e.clientY - r.top - r.height / 2) / (r.height / 2); const l = Math.hypot(dx, dy); if (l > 1) { dx /= l; dy /= l; } this.touch.x = dx; this.touch.y = -dy; knob.style.transform = `translate(${dx * 34}px,${dy * 34}px)`; };
    stick.addEventListener('pointerdown', e => { id = e.pointerId; stick.setPointerCapture(id); set(e); });
    stick.addEventListener('pointermove', e => { if (e.pointerId === id) set(e); });
    const end = () => { id = null; this.touch.x = this.touch.y = 0; knob.style.transform = ''; };
    stick.addEventListener('pointerup', end); stick.addEventListener('pointercancel', end);
    for (const el of root.querySelectorAll('[data-btn]')) {
      const n = el.dataset.btn;
      el.addEventListener('pointerdown', e => { e.preventDefault(); this.touch.btn[n] = true; el.classList.add('on'); });
      const up = () => { this.touch.btn[n] = false; el.classList.remove('on'); };
      el.addEventListener('pointerup', up); el.addEventListener('pointercancel', up); el.addEventListener('pointerleave', up);
    }
  }
}
