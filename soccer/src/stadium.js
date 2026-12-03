// Stadium: pitch (procedural striped grass + line markings), goals with
// rippling nets, corner flags, LED boards, two-tier stands with an animated
// crowd, roof and floodlights. Day and night lighting.
import * as THREE from 'three';
import { PITCH, GOAL, BOX } from './config.js';

const RUN = 7;          // run-off beyond touchlines
const STAND_GAP = 11;   // distance from touchline to first row

export function buildStadium(scene, { night = true, homeColor = '#c8102e', awayColor = '#6cabdd', quality = 'high' } = {}) {
  const S = { night, crowdUniforms: { uTime: { value: 0 }, uExcite: { value: 0 } }, nets: [], boards: [] };
  const L = PITCH.halfL, W = PITCH.halfW;

  // ---------------------------------------------------------------- sky + lights
  const skyGeo = new THREE.SphereGeometry(600, 32, 16);
  const skyMat = new THREE.ShaderMaterial({ side: THREE.BackSide, depthWrite: false, uniforms: { top: { value: new THREE.Color(night ? '#050b1a' : '#3f7fd0') }, mid: { value: new THREE.Color(night ? '#0e1d3a' : '#9cc8ef') }, bot: { value: new THREE.Color(night ? '#1a2236' : '#dfe9ef') } },
    vertexShader: 'varying vec3 vP; void main(){ vP = normalize(position); gl_Position = projectionMatrix*modelViewMatrix*vec4(position,1.); }',
    fragmentShader: `uniform vec3 top, mid, bot; varying vec3 vP; float h(vec3 p){return fract(sin(dot(p,vec3(12.9898,78.233,45.164)))*43758.5453);}
      void main(){ float y=vP.y; vec3 c = y>0.15 ? mix(mid, top, smoothstep(0.15,0.8,y)) : mix(bot, mid, smoothstep(-0.1,0.15,y));
      ${night ? 'vec3 q=floor(vP*400.); float s=step(0.9985,h(q))*smoothstep(0.2,0.6,y); c+=vec3(s);' : ''} gl_FragColor=vec4(c,1.); }` });
  scene.add(new THREE.Mesh(skyGeo, skyMat));
  scene.fog = new THREE.Fog(night ? '#0b1428' : '#c8dceb', 160, 520);

  const hemi = new THREE.HemisphereLight(night ? '#b4c8ee' : '#cfe6ff', night ? '#2f4a2a' : '#4a6a3a', night ? 0.95 : 1.1);
  scene.add(hemi);
  const key = new THREE.DirectionalLight(night ? '#f4f7ff' : '#fff1d6', night ? 2.6 : 3.2);
  key.position.set(night ? -34 : 40, night ? 72 : 80, night ? 52 : 46);
  key.castShadow = true;
  key.shadow.mapSize.set(quality === 'high' ? 4096 : quality === 'medium' ? 2048 : 1024, quality === 'high' ? 4096 : quality === 'medium' ? 2048 : 1024);
  Object.assign(key.shadow.camera, { left: -70, right: 70, top: 50, bottom: -50, near: 10, far: 220 });
  key.shadow.bias = -0.0004; key.shadow.normalBias = 0.02;
  scene.add(key, key.target);
  if (night) { // fill floodlights from the other corners (no shadows)
    for (const [x, z] of [[60, -50], [-60, -50], [60, 50]]) { const l = new THREE.DirectionalLight('#e8eeff', 0.6); l.position.set(x, 60, z); scene.add(l); }
  }
  S.key = key;

  // ---------------------------------------------------------------- ground + grass
  const grassMat = new THREE.MeshStandardMaterial({ color: '#ffffff', roughness: 0.95, metalness: 0 });
  grassMat.onBeforeCompile = sh => {
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vW;').replace('#include <worldpos_vertex>', '#include <worldpos_vertex>\nvW = (modelMatrix*vec4(transformed,1.)).xyz;');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', `#include <common>
      varying vec3 vW;
      float hs(vec2 p){ return fract(sin(dot(p, vec2(127.1,311.7)))*43758.5453); }
      float vn(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.-2.*f); return mix(mix(hs(i),hs(i+vec2(1,0)),f.x), mix(hs(i+vec2(0,1)),hs(i+vec2(1,1)),f.x), f.y); }`)
      .replace('#include <color_fragment>', `#include <color_fragment>
      {
        bool inPitch = abs(vW.x) < ${(L + 1.5).toFixed(1)} && abs(vW.z) < ${(W + 1.5).toFixed(1)};
        float band = mod(floor((vW.x + ${L.toFixed(1)}) / 5.25), 2.0);
        float cross = mod(floor((vW.z + ${W.toFixed(1)}) / 6.8), 2.0);
        float n = vn(vW.xz * 0.35) * 0.55 + vn(vW.xz * 2.7) * 0.3 + vn(vW.xz * 23.0) * 0.15;
        vec3 g1 = vec3(0.105, 0.29, 0.085), g2 = vec3(0.135, 0.345, 0.105);
        vec3 g = mix(g1, g2, inPitch ? band : 0.5);
        if (inPitch) g *= 1.0 + (cross - 0.5) * 0.04;
        g *= 0.86 + n * 0.28;
        float wear = smoothstep(4.0, 0.0, length(vW.xz - vec2(${L.toFixed(1)} - 5.5, 0.0) * vec2(1.0, 1.0)) ) + smoothstep(4.0, 0.0, length(vW.xz + vec2(${L.toFixed(1)} - 5.5, 0.0)));
        g = mix(g, vec3(0.32, 0.27, 0.16), wear * 0.35 * n);
        diffuseColor.rgb = g;
      }`);
  };
  const ground = new THREE.Mesh(new THREE.PlaneGeometry((L + RUN + STAND_GAP) * 2 + 40, (W + RUN + STAND_GAP) * 2 + 40), grassMat);
  ground.rotation.x = -Math.PI / 2; ground.receiveShadow = true; scene.add(ground);

  // line markings as a high-resolution transparent texture
  const LW = 0.12, px = 40; // pixels per meter
  const cw = Math.round((PITCH.L + 4) * px), ch = Math.round((PITCH.W + 4) * px);
  const cnv = document.createElement('canvas'); cnv.width = Math.min(cw, 4400); cnv.height = Math.round(cnv.width * ch / cw);
  const k = cnv.width / (PITCH.L + 4), c = cnv.getContext('2d');
  const X = x => (x + L + 2) * k, Z = z => (z + W + 2) * k;
  c.strokeStyle = 'rgba(255,255,255,0.92)'; c.lineWidth = LW * k; c.lineCap = 'butt';
  const rect = (x0, z0, x1, z1) => c.strokeRect(X(x0), Z(z0), X(x1) - X(x0), Z(z1) - Z(z0));
  rect(-L, -W, L, W);
  c.beginPath(); c.moveTo(X(0), Z(-W)); c.lineTo(X(0), Z(W)); c.stroke();
  c.beginPath(); c.arc(X(0), Z(0), BOX.arc * k, 0, Math.PI * 2); c.stroke();
  for (const s of [-1, 1]) {
    const gx = s * L;
    rect(Math.min(gx, gx - s * BOX.depth), -BOX.halfW, Math.max(gx, gx - s * BOX.depth), BOX.halfW);
    rect(Math.min(gx, gx - s * BOX.sixDepth), -BOX.sixHalfW, Math.max(gx, gx - s * BOX.sixDepth), BOX.sixHalfW);
    const spot = gx - s * BOX.spot;
    c.fillStyle = 'rgba(255,255,255,0.92)'; c.beginPath(); c.arc(X(spot), Z(0), 0.15 * k, 0, Math.PI * 2); c.fill();
    const a = Math.acos((BOX.depth - BOX.spot) / BOX.arc);
    c.beginPath(); if (s > 0) c.arc(X(spot), Z(0), BOX.arc * k, Math.PI - a, Math.PI + a); else c.arc(X(spot), Z(0), BOX.arc * k, -a, a); c.stroke();
    for (const t of [-1, 1]) { c.beginPath(); c.arc(X(gx), Z(t * W), 1 * k, s > 0 ? (t < 0 ? Math.PI / 2 : Math.PI) : (t < 0 ? 0 : -Math.PI / 2), s > 0 ? (t < 0 ? Math.PI : Math.PI * 1.5) : (t < 0 ? Math.PI / 2 : 0)); c.stroke(); }
  }
  c.beginPath(); c.arc(X(0), Z(0), 0.15 * k, 0, Math.PI * 2); c.fill();
  const lineTex = new THREE.CanvasTexture(cnv); lineTex.anisotropy = 16; lineTex.colorSpace = THREE.SRGBColorSpace;
  const lines = new THREE.Mesh(new THREE.PlaneGeometry(PITCH.L + 4, PITCH.W + 4), new THREE.MeshStandardMaterial({ map: lineTex, transparent: true, roughness: 0.9, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -1 }));
  lines.rotation.x = -Math.PI / 2; lines.position.y = 0.005; lines.receiveShadow = true; scene.add(lines);

  // ---------------------------------------------------------------- goals
  const white = new THREE.MeshStandardMaterial({ color: '#f6f6f6', roughness: 0.35, metalness: 0.1 });
  const netTex = (() => { const n = document.createElement('canvas'); n.width = n.height = 64; const x = n.getContext('2d'); x.strokeStyle = 'rgba(255,255,255,0.95)'; x.lineWidth = 3; for (const p of [0, 64]) { x.beginPath(); x.moveTo(p, 0); x.lineTo(p, 64); x.moveTo(0, p); x.lineTo(64, p); x.stroke(); } const t = new THREE.CanvasTexture(n); t.wrapS = t.wrapT = THREE.RepeatWrapping; t.anisotropy = 8; return t; })();
  for (const s of [-1, 1]) {
    const g = new THREE.Group(); g.position.x = s * L; scene.add(g);
    const post = new THREE.CylinderGeometry(GOAL.post, GOAL.post, GOAL.H + GOAL.post, 16);
    for (const z of [-GOAL.halfW, GOAL.halfW]) { const p = new THREE.Mesh(post, white); p.position.set(s * GOAL.post, (GOAL.H + GOAL.post) / 2, z); p.castShadow = true; g.add(p); }
    const bar = new THREE.Mesh(new THREE.CylinderGeometry(GOAL.post, GOAL.post, GOAL.halfW * 2 + GOAL.post * 2, 16), white); bar.rotation.x = Math.PI / 2; bar.position.set(s * GOAL.post, GOAL.H, 0); bar.castShadow = true; g.add(bar);
    const thin = new THREE.MeshStandardMaterial({ color: '#cfcfcf', roughness: 0.5 });
    for (const z of [-GOAL.halfW, GOAL.halfW]) {
      const sp = new THREE.Mesh(new THREE.CylinderGeometry(0.025, 0.025, Math.hypot(GOAL.depth, GOAL.H), 8), thin);
      sp.position.set(s * GOAL.depth / 2, GOAL.H / 2, z); sp.rotation.z = s * Math.atan2(GOAL.depth, GOAL.H); g.add(sp);
      const bot = new THREE.Mesh(new THREE.CylinderGeometry(0.025, 0.025, GOAL.depth, 8), thin); bot.rotation.z = Math.PI / 2; bot.position.set(s * GOAL.depth / 2, 0.03, z); g.add(bot);
    }
    // net: back (rippling), top, sides
    const netMat = new THREE.MeshStandardMaterial({ map: netTex, transparent: true, alphaTest: 0.35, side: THREE.DoubleSide, roughness: 1, color: '#f0f0f0' });
    const backG = new THREE.PlaneGeometry(GOAL.halfW * 2, GOAL.H, 24, 10);
    const tex = (m, rx, ry) => { const mm = m.clone(); mm.map = netTex.clone(); mm.map.repeat.set(rx, ry); mm.map.needsUpdate = true; return mm; };
    const back = new THREE.Mesh(backG, tex(netMat, GOAL.halfW * 2 / 0.12, GOAL.H / 0.12)); back.rotation.y = Math.PI / 2; back.position.set(s * GOAL.depth, GOAL.H / 2, 0); g.add(back);
    const top = new THREE.Mesh(new THREE.PlaneGeometry(Math.hypot(GOAL.depth, 0.0) , GOAL.halfW * 2), tex(netMat, GOAL.depth / 0.12, GOAL.halfW * 2 / 0.12)); top.rotation.x = -Math.PI / 2; top.position.set(s * GOAL.depth / 2, GOAL.H, 0); g.add(top);
    for (const z of [-GOAL.halfW, GOAL.halfW]) {
      const sideG = new THREE.BufferGeometry(); const d = s * GOAL.depth;
      sideG.setAttribute('position', new THREE.Float32BufferAttribute([0, 0, 0, d, 0, 0, d, GOAL.H, 0, 0, 0, 0, d, GOAL.H, 0, 0, GOAL.H, 0], 3));
      sideG.setAttribute('uv', new THREE.Float32BufferAttribute([0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1], 2)); sideG.computeVertexNormals();
      const sd = new THREE.Mesh(sideG, tex(netMat, GOAL.depth / 0.12, GOAL.H / 0.12)); sd.position.z = z; g.add(sd);
    }
    const base = backG.attributes.position.array.slice();
    S.nets.push({ side: s, back, base, amp: 0, hitY: 1, hitZ: 0, t: 0 });
  }

  // corner flags
  for (const sx of [-1, 1]) for (const sz of [-1, 1]) {
    const pole = new THREE.Mesh(new THREE.CylinderGeometry(0.02, 0.02, 1.5, 6), new THREE.MeshStandardMaterial({ color: '#f2f2f2' })); pole.position.set(sx * L, 0.75, sz * W); scene.add(pole);
    const flag = new THREE.Mesh(new THREE.PlaneGeometry(0.45, 0.32), new THREE.MeshStandardMaterial({ color: homeColor, side: THREE.DoubleSide })); flag.position.set(sx * L + 0.23, 1.33, sz * W); scene.add(flag);
  }

  // ---------------------------------------------------------------- LED ad boards
  const SPONS = ['KARST TELECOM', 'NOVA AIR', 'SUMMIT ENERGY', 'BLUEWAVE BANK', 'ORBIT DRINKS', 'FALCON TYRES', 'PEAK SPORTS', 'LUMEN TV'];
  const bc = document.createElement('canvas'); bc.width = 4096; bc.height = 64; const bx = bc.getContext('2d');
  const drawBoards = (off) => {
    const cols = ['#0a2a6e', '#c8102e', '#0b0b0b', '#0f7a3c', '#f2b705', '#5b2a86', '#e85d2a', '#14285a'];
    for (let i = 0; i < 16; i++) {
      const j = (i + off) % SPONS.length; bx.fillStyle = cols[j]; bx.fillRect(i * 256, 0, 256, 64);
      bx.fillStyle = j === 4 ? '#111' : '#fff'; bx.font = '900 34px "Oswald","Arial Narrow",Impact,sans-serif'; bx.textAlign = 'center'; bx.textBaseline = 'middle'; bx.fillText(SPONS[j], i * 256 + 128, 34);
    }
  };
  drawBoards(0);
  const boardTex = new THREE.CanvasTexture(bc); boardTex.colorSpace = THREE.SRGBColorSpace; boardTex.wrapS = THREE.RepeatWrapping; boardTex.anisotropy = 8;
  const boardMat = new THREE.MeshStandardMaterial({ map: boardTex, emissive: '#ffffff', emissiveMap: boardTex, emissiveIntensity: night ? 0.9 : 0.5, roughness: 0.6 });
  const backMat = new THREE.MeshStandardMaterial({ color: '#15171c', roughness: 0.8 });
  const addBoard = (x, z, len, rotY, rep) => {
    const m = new THREE.Mesh(new THREE.BoxGeometry(len, 0.9, 0.12), [backMat, backMat, backMat, backMat, boardMat.clone(), backMat]);
    m.material[4].map = boardTex.clone(); m.material[4].map.repeat.set(rep, 1); m.material[4].map.needsUpdate = true; m.material[4].emissiveMap = m.material[4].map;
    m.position.set(x, 0.45, z); m.rotation.y = rotY; m.castShadow = true; scene.add(m); S.boards.push(m.material[4].map);
  };
  addBoard(0, -(W + 4), PITCH.L + 10, 0, 3.6); addBoard(0, W + 4, PITCH.L + 10, Math.PI, 3.6);
  for (const s of [-1, 1]) for (const zz of [-1, 1]) addBoard(s * (L + 5), zz * (GOAL.halfW + 14), 24, s > 0 ? -Math.PI / 2 : Math.PI / 2, 0.8);

  // ---------------------------------------------------------------- stands + crowd
  const standMat = new THREE.MeshStandardMaterial({ color: night ? '#262a33' : '#4a4f5a', roughness: 0.9 });
  const seatMat = new THREE.MeshStandardMaterial({ color: night ? '#1d2a4a' : '#2a3f6e', roughness: 0.8 });
  const crowdPal = [homeColor, homeColor, homeColor, '#f2f2f2', '#202020', '#3a3a3a', awayColor, '#7a1f1f', '#1f3a7a', '#d8c9a8', '#6a6a6a', homeColor];
  const crowdPos = [], crowdCol = [], crowdRot = [];
  const tiers = [{ y0: 1.2, d0: STAND_GAP, rows: 16, rise: 0.42, run: 0.82 }, { y0: 9.5, d0: STAND_GAP + 15, rows: 14, rise: 0.55, run: 0.85 }];
  const sides = [
    { axis: 'z', sign: -1, len: PITCH.L + 2 * RUN + 6 }, { axis: 'z', sign: 1, len: PITCH.L + 2 * RUN + 6 },
    { axis: 'x', sign: -1, len: PITCH.W + 2 * RUN + 6 }, { axis: 'x', sign: 1, len: PITCH.W + 2 * RUN + 6 }];
  const tmpC = new THREE.Color();
  for (const sd of sides) {
    const edge = sd.axis === 'z' ? W + RUN : L + RUN;
    for (const t of tiers) {
      // stepped concrete
      const steps = new THREE.Group();
      for (let r = 0; r < t.rows; r++) {
        const dist = edge + t.d0 - RUN + r * t.run, y = t.y0 + r * t.rise;
        const box = new THREE.Mesh(new THREE.BoxGeometry(sd.len + (dist - edge) * 2, t.rise, t.run), r % 2 ? standMat : seatMat);
        if (sd.axis === 'z') { box.position.set(0, y - t.rise / 2, sd.sign * (dist + t.run / 2)); }
        else { box.position.set(sd.sign * (dist + t.run / 2), y - t.rise / 2, 0); box.rotation.y = Math.PI / 2; }
        box.receiveShadow = true; steps.add(box);
        // crowd on this row
        const len = sd.len + (dist - edge) * 2 - 4, n = Math.floor(len / 0.62);
        for (let i = 0; i < n; i++) {
          if (Math.random() < (quality === 'low' ? 0.55 : 0.08)) continue;
          const u = -len / 2 + (i + 0.5) * len / n + (Math.random() - 0.5) * 0.15;
          const pos = sd.axis === 'z' ? [u, y + 0.05, sd.sign * (dist + 0.35)] : [sd.sign * (dist + 0.35), y + 0.05, u];
          crowdPos.push(pos); crowdRot.push(sd.axis === 'z' ? (sd.sign < 0 ? 0 : Math.PI) : (sd.sign < 0 ? Math.PI / 2 : -Math.PI / 2));
          tmpC.set(crowdPal[Math.floor(Math.random() * crowdPal.length)]).convertSRGBToLinear().multiplyScalar(0.7 + Math.random() * 0.5); crowdCol.push(tmpC.r, tmpC.g, tmpC.b);
        }
      }
      // back wall
      const top = t.y0 + t.rows * t.rise, far = edge + t.d0 - RUN + t.rows * t.run;
      const wall = new THREE.Mesh(new THREE.BoxGeometry(sd.len + (far - edge) * 2, 2.2, 0.6), standMat);
      if (sd.axis === 'z') wall.position.set(0, top + 1.1, sd.sign * (far + 0.3)); else { wall.position.set(sd.sign * (far + 0.3), top + 1.1, 0); wall.rotation.y = Math.PI / 2; }
      steps.add(wall); scene.add(steps);
    }
    // tier fascia (advert band between tiers)
    const fDist = edge + tiers[1].d0 - RUN - 0.2;
    const fascia = new THREE.Mesh(new THREE.BoxGeometry(sd.len + (fDist - edge) * 2, 1.6, 0.3), new THREE.MeshStandardMaterial({ color: '#0c0f16', emissive: sd.axis === 'z' ? homeColor : '#20304a', emissiveIntensity: night ? 0.35 : 0.15 }));
    if (sd.axis === 'z') fascia.position.set(0, tiers[1].y0 - 1.1, sd.sign * fDist); else { fascia.position.set(sd.sign * fDist, tiers[1].y0 - 1.1, 0); fascia.rotation.y = Math.PI / 2; }
    scene.add(fascia);
    // roof with floodlight strip
    const roofDist = edge + tiers[1].d0 - RUN + tiers[1].rows * tiers[1].run + 0.6, roofY = tiers[1].y0 + tiers[1].rows * tiers[1].rise + 7;
    const depth = roofDist - (edge + 6);
    const roof = new THREE.Mesh(new THREE.BoxGeometry(sd.len + (roofDist - edge) * 2, 0.6, depth), new THREE.MeshStandardMaterial({ color: '#2b2f38', roughness: 0.7, metalness: 0.3 }));
    if (sd.axis === 'z') roof.position.set(0, roofY, sd.sign * (edge + 6 + depth / 2)); else { roof.position.set(sd.sign * (edge + 6 + depth / 2), roofY, 0); roof.rotation.y = Math.PI / 2; }
    scene.add(roof);
    const lamp = new THREE.Mesh(new THREE.BoxGeometry(sd.len * 0.86, 0.5, 0.5), new THREE.MeshStandardMaterial({ color: '#ffffff', emissive: '#fff8e6', emissiveIntensity: night ? 3.5 : 0.3 }));
    if (sd.axis === 'z') lamp.position.set(0, roofY - 0.5, sd.sign * (edge + 6.3)); else { lamp.position.set(sd.sign * (edge + 6.3), roofY - 0.5, 0); lamp.rotation.y = Math.PI / 2; }
    scene.add(lamp);
  }
  // corner infill: dark blocks so the bowl reads closed
  for (const sx of [-1, 1]) for (const sz of [-1, 1]) {
    const blk = new THREE.Mesh(new THREE.BoxGeometry(34, 26, 34), standMat); blk.position.set(sx * (L + RUN + 26), 12, sz * (W + RUN + 26)); scene.add(blk);
  }
  // crowd instanced mesh (simple torso+head quad, animated in shader)
  const fig = new THREE.PlaneGeometry(0.5, 1.0); fig.translate(0, 0.5, 0);
  const crowdMat = new THREE.MeshLambertMaterial({ color: '#ffffff' });
  crowdMat.onBeforeCompile = sh => {
    Object.assign(sh.uniforms, S.crowdUniforms);
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nuniform float uTime, uExcite; varying vec2 vUv2;')
      .replace('#include <begin_vertex>', `#include <begin_vertex>
        vUv2 = uv;
        float ph = float(gl_InstanceID) * 1.618;
        float bob = sin(uTime * (2.0 + fract(ph) * 3.0) + ph * 6.28) * 0.04 * (0.3 + uExcite);
        float jump = max(0.0, sin(uTime * 7.0 + ph * 9.0)) * 0.35 * uExcite * step(0.45, fract(ph * 3.7));
        transformed.y += bob + jump;`);
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec2 vUv2;')
      .replace('#include <color_fragment>', `#include <color_fragment>
        vec2 q = vUv2 - vec2(0.5, 0.0);
        float head = length((vUv2 - vec2(0.5, 0.84)) * vec2(1.0, 1.25)) - 0.16;
        float body = max(abs(q.x) - 0.36 + q.y * 0.08, q.y - 0.66);
        if (min(head, body) > 0.0) discard;
        if (head < 0.0 && body > -0.02) diffuseColor.rgb = vec3(0.55, 0.40, 0.30) * (0.6 + 0.4 * diffuseColor.r);`);
  };
  const crowd = new THREE.InstancedMesh(fig, crowdMat, crowdPos.length);
  const m4 = new THREE.Matrix4(), q4 = new THREE.Quaternion(), e = new THREE.Euler(), one = new THREE.Vector3(1, 1, 1);
  crowdPos.forEach((p, i) => { e.set(-0.12, crowdRot[i], 0); q4.setFromEuler(e); m4.compose(new THREE.Vector3(...p), q4, one.set(1, 0.95 + Math.random() * 0.15, 1)); crowd.setMatrixAt(i, m4); crowd.setColorAt(i, tmpC.setRGB(crowdCol[i * 3], crowdCol[i * 3 + 1], crowdCol[i * 3 + 2])); });
  crowd.frustumCulled = false; scene.add(crowd);
  S.crowdCount = crowdPos.length;

  // ---------------------------------------------------------------- update
  let boardT = 0, boardShift = 0;
  S.update = (dt, excite) => {
    S.crowdUniforms.uTime.value += dt;
    S.crowdUniforms.uExcite.value += (excite - S.crowdUniforms.uExcite.value) * Math.min(1, dt * 2);
    boardT += dt; if (boardT > 6) { boardT = 0; boardShift = (boardShift + 1) % SPONS.length; drawBoards(boardShift); for (const t of S.boards) t.needsUpdate = true; boardTex.needsUpdate = true; }
    for (const n of S.nets) {
      if (n.amp < 1e-3) continue;
      n.t += dt; n.amp *= Math.exp(-dt * 3.2);
      const pos = n.back.geometry.attributes.position, a = pos.array;
      for (let i = 0; i < a.length; i += 3) {
        const bx2 = n.base[i], by = n.base[i + 1];
        const d = Math.hypot(bx2 + n.hitZ, by - (n.hitY - GOAL.H / 2));
        a[i + 2] = n.base[i + 2] + n.side * n.amp * Math.exp(-d * d * 0.6) * (0.6 + 0.4 * Math.cos(n.t * 9)) * 0.55;
      }
      pos.needsUpdate = true;
    }
  };
  S.netHit = (side, y, z, power) => { const n = S.nets.find(q => q.side === side); if (!n) return; n.amp = Math.min(1.2, power / 18); n.t = 0; n.hitY = y; n.hitZ = z; };
  return S;
}
