// Procedural, smoothly skinned footballer built around the mocap skeleton.
// Body parts are lofted tubes/ellipsoids in the rest pose; every vertex is
// weighted to its two nearest candidate bones so joints bend smoothly.
import * as THREE from 'three';

const TORSO_SCALE = { Spine: 1.32, Spine1: 1.32, Neck1: 1.15, Head: 1.1, LeftArm: 1.12, RightArm: 1.12 };

export class Rig {
  constructor(lib) {
    this.lib = lib;
    const J = lib.J;
    this.offsets = lib.offsets.map((o, j) => {
      const s = TORSO_SCALE[lib.names[j]] || 1;
      return lib.names[j].endsWith('Arm') ? [o[0], o[1] * s, o[2]] : o.map(v => v * s);
    });
    this.world = [];
    for (let j = 0; j < J; j++) {
      const p = lib.parents[j], o = this.offsets[j];
      this.world[j] = p < 0 ? new THREE.Vector3(...o) : new THREE.Vector3(...o).add(this.world[p]);
    }
    const I = lib.index, W = this.world, v = (x, y, z) => new THREE.Vector3(x, y, z);
    // bone segments used for skin weighting (start -> end in rest pose)
    const seg = {};
    const childOf = n => W[I[n]];
    seg.Hips = [W[I.Hips], v(0, -0.12, 0.01)];
    seg.LHipJoint = [W[I.Hips], childOf('LeftUpLeg')];
    seg.RHipJoint = [W[I.Hips], childOf('RightUpLeg')];
    seg.LowerBack = [W[I.Hips], W[I.Spine]];
    seg.Spine = [W[I.Spine], W[I.Spine1]];
    seg.Spine1 = [W[I.Spine1], W[I.Neck1].clone().add(v(0, -0.02, 0))];
    seg.Neck = [W[I.Spine1], W[I.Neck1]];
    seg.Neck1 = [W[I.Neck1], W[I.Head]];
    seg.Head = [W[I.Head], W[I.Head].clone().add(v(0, 0.2, 0.01))];
    for (const s of ['Left', 'Right']) {
      seg[s + 'UpLeg'] = [childOf(s + 'UpLeg'), childOf(s + 'Leg')];
      seg[s + 'Leg'] = [childOf(s + 'Leg'), childOf(s + 'Foot')];
      seg[s + 'Foot'] = [childOf(s + 'Foot'), childOf(s + 'ToeBase')];
      const t = childOf(s + 'ToeBase'), d = t.clone().sub(childOf(s + 'Foot')).normalize();
      seg[s + 'ToeBase'] = [t, t.clone().add(d.multiplyScalar(0.07))];
      seg[s + 'Shoulder'] = [W[I.Spine1].clone().add(v(0, 0.05, -0.02)), childOf(s + 'Arm')];
      seg[s + 'Arm'] = [childOf(s + 'Arm'), childOf(s + 'ForeArm')];
      seg[s + 'ForeArm'] = [childOf(s + 'ForeArm'), childOf(s + 'Hand')];
      const h = childOf(s + 'Hand'), hd = h.clone().sub(childOf(s + 'ForeArm')).normalize();
      seg[s + 'Hand'] = [h, h.clone().add(hd.multiplyScalar(0.1))];
    }
    this.seg = seg;
  }
}

// ----------------------------------------------------------- geometry builder
class Builder {
  constructor(rig) { this.rig = rig; this.pos = []; this.col = []; this.idx = []; this.si = []; this.sw = []; this.kit = []; this.kitMask = 0; }
  weights(p, cands) {
    const I = this.rig.lib.index, best = [];
    const ab = new THREE.Vector3(), ap = new THREE.Vector3();
    for (const n of cands) {
      const [a, b] = this.rig.seg[n]; ab.subVectors(b, a); ap.subVectors(p, a);
      const t = THREE.MathUtils.clamp(ap.dot(ab) / Math.max(1e-6, ab.lengthSq()), 0, 1);
      const d = ap.sub(ab.multiplyScalar(t)).length();
      best.push({ j: I[n], d });
    }
    best.sort((x, y) => x.d - y.d);
    const w = best.slice(0, 2).map(b => 1 / Math.pow(b.d + 0.012, 4));
    const s = w[0] + (w[1] || 0);
    return [best[0].j, best[1] ? best[1].j : best[0].j, w[0] / s, (w[1] || 0) / s];
  }
  vert(p, c, cands) {
    const [j0, j1, w0, w1] = this.weights(p, cands);
    this.pos.push(p.x, p.y, p.z); this.col.push(c.r, c.g, c.b);
    this.si.push(j0, j1, 0, 0); this.sw.push(w0, w1, 0, 0); this.kit.push(c.kitMask ? 1 : 0);
    return this.pos.length / 3 - 1;
  }
  // loft through rings: ring = {c: center, t: tangent, u: side axis, a: radius along u, b: radius along u x t, col(s, ang, p)}
  loft(rings, cands, segs = 14, caps = true) {
    const start = this.pos.length / 3, n = rings.length;
    const tmp = new THREE.Vector3(), w = new THREE.Vector3();
    rings.forEach((r, i) => {
      w.crossVectors(r.t, r.u).normalize();
      for (let k = 0; k < segs; k++) {
        const ang = k / segs * Math.PI * 2, ca = Math.cos(ang), sa = Math.sin(ang);
        tmp.copy(r.c).addScaledVector(r.u, ca * r.a).addScaledVector(w, sa * r.b);
        this.vert(tmp.clone(), r.col(i / (n - 1), ang, tmp), cands);
      }
    });
    for (let i = 0; i < n - 1; i++) for (let k = 0; k < segs; k++) {
      const a = start + i * segs + k, b = start + i * segs + (k + 1) % segs, c = a + segs, d = b + segs;
      this.idx.push(a, c, b, b, c, d);
    }
    if (caps) for (const [ri, flip] of [[0, true], [n - 1, false]]) {
      const r = rings[ri], cen = this.vert(r.c.clone().addScaledVector(r.t, (flip ? -1 : 1) * Math.min(r.a, r.b) * 0.6), r.col(ri / (n - 1), 0, r.c), cands);
      for (let k = 0; k < segs; k++) {
        const a = start + ri * segs + k, b = start + ri * segs + (k + 1) % segs;
        if (flip) this.idx.push(cen, b, a); else this.idx.push(cen, a, b);
      }
    }
  }
  ellipsoid(c, rx, ry, rz, colFn, cands, wseg = 18, hseg = 14) {
    const start = this.pos.length / 3;
    for (let i = 0; i <= hseg; i++) {
      const v = i / hseg, th = v * Math.PI;
      for (let k = 0; k <= wseg; k++) {
        const ph = k / wseg * Math.PI * 2;
        const n = new THREE.Vector3(Math.sin(th) * Math.sin(ph), Math.cos(th), Math.sin(th) * Math.cos(ph));
        const p = new THREE.Vector3(c.x + n.x * rx, c.y + n.y * ry, c.z + n.z * rz);
        this.vert(p, colFn(n, p), cands);
      }
    }
    for (let i = 0; i < hseg; i++) for (let k = 0; k < wseg; k++) {
      const a = start + i * (wseg + 1) + k, b = a + 1, c2 = a + wseg + 1, d = c2 + 1;
      this.idx.push(a, c2, b, b, c2, d);
    }
  }
  geometry() {
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(this.pos, 3));
    g.setAttribute('color', new THREE.Float32BufferAttribute(this.col, 3));
    g.setAttribute('skinIndex', new THREE.Uint16BufferAttribute(this.si, 4));
    g.setAttribute('skinWeight', new THREE.Float32BufferAttribute(this.sw, 4));
    g.setAttribute('aKit', new THREE.Float32BufferAttribute(this.kit, 1));
    g.setAttribute('aRest', new THREE.Float32BufferAttribute(this.pos.slice(), 3));
    g.setIndex(this.idx); g.computeVertexNormals();
    return g;
  }
}

const C = h => new THREE.Color(h).convertSRGBToLinear();
const PATTERNS = { plain: 0, stripes: 1, hoops: 2, halves: 3, sash: 4 };
export function kitMaterial(kit) {
  const mat = new THREE.MeshStandardMaterial({ vertexColors: true, roughness: 0.68, metalness: 0.0 });
  const uAlt = { value: C(kit.alt || kit.trim) }, uPat = { value: PATTERNS[kit.pattern || 'plain'] };
  mat.onBeforeCompile = sh => {
    sh.uniforms.uAlt = uAlt; sh.uniforms.uPat = uPat;
    sh.vertexShader = sh.vertexShader.replace('#include <common>', '#include <common>\nattribute float aKit; attribute vec3 aRest; varying float vKit; varying vec3 vRest;')
      .replace('#include <begin_vertex>', '#include <begin_vertex>\nvKit = aKit; vRest = aRest;');
    sh.fragmentShader = sh.fragmentShader.replace('#include <common>', '#include <common>\nuniform vec3 uAlt; uniform int uPat; varying float vKit; varying vec3 vRest;')
      .replace('#include <color_fragment>', `#include <color_fragment>
      if (vKit > 0.5 && uPat > 0) {
        float s = 0.0;
        if (uPat == 1) s = sin(vRest.x * 52.0);
        else if (uPat == 2) s = sin(vRest.y * 40.0);
        else if (uPat == 3) s = vRest.x;
        else if (uPat == 4) s = (0.045 - abs(vRest.x - (vRest.y - 0.15) * 0.9)) * (vRest.z > 0.0 ? 1.0 : -1.0);
        float w = max(fwidth(s), 1e-4);
        diffuseColor.rgb = mix(diffuseColor.rgb, uAlt, uPat == 4 ? smoothstep(-w, w, s) : 1.0 - smoothstep(-w, w, s));
      }`);
  };
  mat.customProgramCacheKey = () => 'kit';
  return mat;
}
function limbRings(a, b, ref, prof, colFn, n = 10) {
  // prof(s) -> [ra, rb]; rings from a to b
  const t = b.clone().sub(a).normalize();
  const u = ref.clone().sub(t.clone().multiplyScalar(ref.dot(t))).normalize();
  const rings = [];
  for (let i = 0; i < n; i++) {
    const s = i / (n - 1), [ra, rb] = prof(s);
    rings.push({ c: a.clone().lerp(b, s), t, u, a: ra, b: rb, col: (ss, ang, p) => colFn(s, ang, p) });
  }
  return rings;
}

// kit: {shirt, trim, shorts, socks, boots, pattern, alt}; look: {skin, hair, hairStyle}
export function buildPlayer(rig, kit, look) {
  const B = new Builder(rig), W = rig.world, I = rig.lib.index, v = (x, y, z) => new THREE.Vector3(x, y, z);
  const skin = C(look.skin), hair = C(look.hair), shirt = C(kit.shirt), alt = C(kit.alt || kit.trim), trim = C(kit.trim),
    shorts = C(kit.shorts), socks = C(kit.socks), boots = C(kit.boots), sole = C('#d8d8d0'), gk = !!kit.gloves;
  const pattern = kit.pattern || 'plain';
  const shirtK = shirt.clone(); shirtK.kitMask = true;
  const shirtAt = () => shirtK;
  // ---- torso (pelvis -> neck), weighted to the spine chain
  const torsoC = ['Hips', 'LowerBack', 'Spine', 'Spine1', 'Neck', 'LeftShoulder', 'RightShoulder'];
  const yS = W[I.Spine].y, yS1 = W[I.Spine1].y, yN = W[I.Neck1].y;
  const tprof = [ // y, width, depth, zoff
    [-0.15, 0.152, 0.106, 0.0], [-0.07, 0.162, 0.110, 0.0], [-0.012, 0.155, 0.104, 0.0], [0.004, 0.153, 0.103, 0.0], [yS * 0.6, 0.138, 0.094, 0.0],
    [yS, 0.142, 0.096, 0.004], [(yS + yS1) / 2, 0.165, 0.108, 0.008], [yS1, 0.182, 0.110, 0.006], [yS1 + (yN - yS1) * 0.45, 0.190, 0.100, -0.004],
    [yS1 + (yN - yS1) * 0.8, 0.150, 0.085, -0.01], [yN - 0.02, 0.06, 0.055, -0.005]];
  const torsoRings = tprof.map(([y, a, b, z], i) => ({
    c: v(0, y, -0.012 + z), t: v(0, 1, 0), u: v(1, 0, 0), a, b,
    col: (s, ang, p) => {
      if (i <= 2) return shorts;
      if (i === tprof.length - 1) return skin;
      if (i === tprof.length - 2 && Math.cos(ang) > -0.2 && Math.sin(ang) > 0.55) return trim; // collar front
      return shirtAt(p);
    } }));
  B.loft(torsoRings, torsoC, 36, true);
  // ---- legs
  for (const s of ['Left', 'Right']) {
    const hip = W[I[s + 'UpLeg']], knee = W[I[s + 'Leg']], ank = W[I[s + 'Foot']], toe = W[I[s + 'ToeBase']];
    const fwd = v(0, 0, 1);
    // short legs (shorts) + thigh
    B.loft(limbRings(hip.clone().add(v(s === 'Left' ? -0.02 : 0.02, 0.06, 0)), knee, fwd,
      t => { const r = 0.092 - 0.03 * t + 0.008 * Math.sin(t * Math.PI); return [r, r * 0.95]; },
      t => t < 0.42 ? (t > 0.38 ? trim : shorts) : skin, 12), ['Hips', s + 'UpLeg', s + 'Leg', s[0] + 'HipJoint'], 20, false);
    B.ellipsoid(knee.clone().add(v(0, 0.0, 0.004)), 0.05, 0.054, 0.05, () => skin, [s + 'UpLeg', s + 'Leg'], 12, 10);
    // shin + sock
    B.loft(limbRings(knee, ank, fwd, t => { const r = 0.056 + 0.012 * Math.sin(Math.min(1, t * 1.6) * Math.PI) - 0.02 * t; return [r, r]; },
      t => t < 0.14 ? skin : (t < 0.2 ? trim : socks), 12), [s + 'UpLeg', s + 'Leg', s + 'Foot'], 18, false);
    // boot: ankle -> toe -> tip, flattened
    const tip = rig.seg[s + 'ToeBase'][1];
    const heel = ank.clone().add(v(0, -0.035, -0.07));
    const bootRings = [];
    const path = [heel, ank.clone().add(v(0, -0.02, -0.01)), ank.clone().lerp(toe, 0.5).add(v(0, -0.015, 0)), toe.clone().add(v(0, 0.0, 0)), tip.clone().add(v(0, -0.005, 0))];
    const rad = [[0.042, 0.035], [0.05, 0.05], [0.048, 0.04], [0.047, 0.032], [0.03, 0.022]];
    for (let k = 0; k < path.length; k++) {
      const a = path[Math.max(0, k - 1)], b = path[Math.min(path.length - 1, k + 1)];
      bootRings.push({ c: path[k], t: b.clone().sub(a).normalize(), u: v(1, 0, 0), a: rad[k][0], b: rad[k][1],
        col: (s2, ang) => Math.sin(ang) < -0.75 ? sole : (k === 2 && Math.abs(Math.cos(ang)) > 0.6 ? trim : boots) });
    }
    B.loft(bootRings, [s + 'Leg', s + 'Foot', s + 'ToeBase'], 14, true);
  }
  // ---- arms
  for (const s of ['Left', 'Right']) {
    const sh = W[I[s + 'Arm']], el = W[I[s + 'ForeArm']], wr = W[I[s + 'Hand']], up = v(0, 1, 0);
    const sl = kit.longSleeves ? 1.1 : 0.42;
    B.loft(limbRings(sh.clone().add(v(s === 'Left' ? -0.04 : 0.04, -0.01, 0)), el, up, t => { const r = 0.058 - 0.02 * t + 0.006 * Math.sin(t * Math.PI); return [r, r * 0.92]; },
      t => t < sl ? (t > sl - 0.06 && !kit.longSleeves ? trim : shirtAt()) : skin, 10), [s + 'Shoulder', s + 'Arm', s + 'ForeArm', 'Spine1'], 16, false);
    B.ellipsoid(sh.clone().add(v(s === 'Left' ? -0.035 : 0.035, -0.022, -0.004)), 0.062, 0.058, 0.06, () => shirtAt(), [s + 'Shoulder', s + 'Arm', 'Spine1'], 16, 12);
    B.ellipsoid(el, 0.041, 0.041, 0.041, () => kit.longSleeves ? shirtAt() : skin, [s + 'Arm', s + 'ForeArm'], 10, 8);
    B.loft(limbRings(el, wr, up, t => { const r = 0.04 - 0.012 * t + 0.005 * Math.sin(t * Math.PI); return [r, r * 0.85]; },
      t => kit.longSleeves && t < 0.85 ? shirtAt() : skin, 9), [s + 'Arm', s + 'ForeArm', s + 'Hand'], 14, false);
    const hd = rig.seg[s + 'Hand'][1].clone().sub(wr).normalize();
    B.ellipsoid(wr.clone().addScaledVector(hd, 0.055), 0.045, 0.028, 0.04, () => gk ? C(kit.gloves) : skin, [s + 'ForeArm', s + 'Hand'], 10, 8);
  }
  // ---- neck + head
  const neckTop = W[I.Head].clone(), neckBot = W[I.Neck1].clone().add(v(0, -0.06, 0));
  B.loft(limbRings(neckBot, neckTop.clone().add(v(0, 0.03, 0)), v(1, 0, 0), () => [0.052, 0.05], () => skin, 5), ['Spine1', 'Neck', 'Neck1', 'Head'], 12, false);
  const hc = W[I.Head].clone().add(v(0, 0.1, 0.012));
  const style = look.hairStyle ?? 0;
  B.ellipsoid(hc, 0.092, 0.115, 0.104, (n, p) => {
    const front = n.z > 0.35, eyeL = Math.hypot(n.x - 0.33, n.y - 0.08) < 0.11 && n.z > 0.75, eyeR = Math.hypot(n.x + 0.33, n.y - 0.08) < 0.11 && n.z > 0.75;
    if (eyeL || eyeR) return C('#1a1410');
    if (Math.abs(n.x) < 0.25 && n.y < -0.25 && n.y > -0.4 && n.z > 0.85) return C('#a0584a'); // mouth
    const hairLine = style === 2 ? 0.75 : style === 1 ? 0.15 : 0.32;
    if (style !== 3 && (n.y > hairLine + (front ? 0.18 : -0.1) || (!front && n.y > -0.2 && style !== 2))) return hair;
    if (look.beard && n.y < -0.35 && n.z > 0.1) return hair;
    return skin;
  }, ['Neck1', 'Head'], 22, 18);
  // ears
  for (const sx of [-1, 1]) B.ellipsoid(hc.clone().add(v(sx * 0.09, -0.005, -0.005)), 0.014, 0.03, 0.02, () => skin, ['Head'], 6, 5);
  // nose
  B.ellipsoid(hc.clone().add(v(0, -0.01, 0.103)), 0.014, 0.022, 0.016, () => skin, ['Head'], 6, 5);

  const geom = B.geometry();
  const mat = kitMaterial(kit);
  // bones
  const bones = rig.lib.names.map((n, j) => { const b = new THREE.Bone(); b.name = n; b.position.fromArray(rig.offsets[j]); return b; });
  rig.lib.parents.forEach((p, j) => { if (p >= 0) bones[p].add(bones[j]); });
  const mesh = new THREE.SkinnedMesh(geom, mat);
  mesh.add(bones[0]);
  mesh.bind(new THREE.Skeleton(bones));
  mesh.castShadow = true; mesh.receiveShadow = false; mesh.frustumCulled = false;
  return { mesh, bones };
}

export function numberDecal(num, colour, outline) {
  const c = document.createElement('canvas'); c.width = 128; c.height = 128; const x = c.getContext('2d');
  x.font = '900 92px "Oswald", "Arial Narrow", Impact, sans-serif'; x.textAlign = 'center'; x.textBaseline = 'middle';
  x.lineWidth = 8; x.strokeStyle = outline; x.strokeText(String(num), 64, 70); x.fillStyle = colour; x.fillText(String(num), 64, 70);
  const tex = new THREE.CanvasTexture(c); tex.colorSpace = THREE.SRGBColorSpace; tex.anisotropy = 4;
  return new THREE.Mesh(new THREE.PlaneGeometry(0.2, 0.2), new THREE.MeshStandardMaterial({ map: tex, transparent: true, roughness: 0.8, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2 }));
}
