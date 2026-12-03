// Synthesized stadium audio: crowd bed with chants and swells, whistle,
// ball strikes, net, woodwork, goal roar. No external files.
export class Audio {
  constructor() { this.ctx = null; this.muted = false; }
  start() {
    if (this.ctx) { if (this.ctx.state === 'suspended') this.ctx.resume(); return; }
    const C = window.AudioContext || window.webkitAudioContext; if (!C) return;
    const a = this.ctx = new C(); this.master = a.createGain(); this.master.gain.value = this.muted ? 0 : 0.8; this.master.connect(a.destination);
    const len = a.sampleRate * 3, buf = a.createBuffer(2, len, a.sampleRate);
    for (let ch = 0; ch < 2; ch++) { const d = buf.getChannelData(ch); let b0 = 0, b1 = 0, b2 = 0; for (let i = 0; i < len; i++) { const w = Math.random() * 2 - 1; b0 = 0.99765 * b0 + w * 0.099; b1 = 0.963 * b1 + w * 0.2965; b2 = 0.57 * b2 + w * 1.0527; d[i] = (b0 + b1 + b2 + w * 0.1848) * 0.12; } }
    this.noise = buf;
    // crowd bed: pink noise through a vocal-ish band, slowly modulated
    const src = a.createBufferSource(); src.buffer = buf; src.loop = true;
    const bp = a.createBiquadFilter(); bp.type = 'bandpass'; bp.frequency.value = 650; bp.Q.value = 0.6;
    const lp = a.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 2400;
    this.crowd = a.createGain(); this.crowd.gain.value = 0.35;
    src.connect(bp).connect(lp).connect(this.crowd).connect(this.master); src.start();
    this.crowdBp = bp;
    // chant: periodic formant swells
    const chant = a.createBufferSource(); chant.buffer = buf; chant.loop = true;
    const f1 = a.createBiquadFilter(); f1.type = 'bandpass'; f1.frequency.value = 520; f1.Q.value = 6;
    this.chant = a.createGain(); this.chant.gain.value = 0;
    chant.connect(f1).connect(this.chant).connect(this.master); chant.start(); this.chantF = f1;
    this.chantT = 0;
  }
  setMuted(m) { this.muted = m; if (this.master) this.master.gain.value = m ? 0 : 0.8; }
  update(dt, excite) {
    if (!this.ctx) return; const t = this.ctx.currentTime;
    this.crowd.gain.setTargetAtTime(0.22 + excite * 0.7, t, 0.4); this.crowdBp.frequency.setTargetAtTime(560 + excite * 500, t, 0.5);
    this.chantT += dt; const beat = Math.sin(this.chantT * Math.PI * 1.6) > 0.3;
    this.chant.gain.setTargetAtTime(beat ? 0.18 + excite * 0.12 : 0.03, t, 0.08); this.chantF.frequency.setTargetAtTime(beat ? 600 : 470, t, 0.1);
  }
  burst(dur, freq, q, gain, type = 'bandpass', at = 0) {
    if (!this.ctx) return; const a = this.ctx, t = a.currentTime + at;
    const s = a.createBufferSource(); s.buffer = this.noise; const f = a.createBiquadFilter(); f.type = type; f.frequency.value = freq; f.Q.value = q;
    const g = a.createGain(); g.gain.setValueAtTime(0.0001, t); g.gain.exponentialRampToValueAtTime(gain, t + Math.min(0.05, dur * 0.2)); g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
    s.connect(f).connect(g).connect(this.master); s.start(t, Math.random()); s.stop(t + dur + 0.05);
  }
  tone(freq, dur, gain, type = 'sine', slide = 1, at = 0) {
    if (!this.ctx) return; const a = this.ctx, t = a.currentTime + at, o = a.createOscillator(), g = a.createGain();
    o.type = type; o.frequency.setValueAtTime(freq, t); if (slide !== 1) o.frequency.exponentialRampToValueAtTime(freq * slide, t + dur);
    g.gain.setValueAtTime(gain, t); g.gain.exponentialRampToValueAtTime(0.0001, t + dur); o.connect(g).connect(this.master); o.start(t); o.stop(t + dur + 0.02);
  }
  kick(power) { const p = Math.min(1, power / 30); this.tone(110, 0.12, 0.25 + p * 0.45, 'sine', 0.45); this.burst(0.06, 1800, 1.2, 0.08 + p * 0.25, 'bandpass'); }
  touch() { this.tone(160, 0.05, 0.06, 'sine', 0.6); }
  whistle(kind = 'short') {
    const blasts = kind === 'final' ? [0, 0.45, 0.9] : kind === 'end' ? [0, 0.45] : [0];
    for (const at of blasts) { const dur = kind === 'final' && at === 0.9 ? 0.9 : 0.32; if (!this.ctx) return;
      const a = this.ctx, t = a.currentTime + at, o = a.createOscillator(), o2 = a.createOscillator(), lfo = a.createOscillator(), lg = a.createGain(), g = a.createGain();
      o.frequency.value = 2650; o2.frequency.value = 2710; o.type = o2.type = 'square'; lfo.frequency.value = 28; lg.gain.value = 180; lfo.connect(lg); lg.connect(o.frequency); lg.connect(o2.frequency);
      const f = a.createBiquadFilter(); f.type = 'bandpass'; f.frequency.value = 2700; f.Q.value = 3;
      g.gain.setValueAtTime(0.0001, t); g.gain.exponentialRampToValueAtTime(0.12, t + 0.02); g.gain.setValueAtTime(0.12, t + dur - 0.05); g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
      o.connect(f); o2.connect(f); f.connect(g).connect(this.master); for (const x of [o, o2, lfo]) { x.start(t); x.stop(t + dur + 0.05); } }
  }
  net() { this.burst(0.35, 3200, 0.8, 0.25, 'highpass'); }
  post() { this.tone(620, 0.5, 0.3, 'triangle', 0.98); this.tone(1310, 0.35, 0.15, 'sine', 0.99); this.ooh(); }
  ooh() { this.burst(1.4, 420, 2.5, 0.45, 'bandpass'); }
  roar(big = true) { this.burst(big ? 4.5 : 2, 700, 0.5, big ? 1.1 : 0.5, 'bandpass'); this.burst(big ? 4 : 1.8, 1500, 0.8, big ? 0.5 : 0.25, 'bandpass', 0.1); }
  boo() { this.burst(1.6, 300, 3, 0.35, 'bandpass'); }
}
