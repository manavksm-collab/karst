// Fictional clubs, kits, formations and generated squads.
// Formation coordinates: x = 0 own goal line .. 1 opponent goal line,
// z = -1 (left touchline) .. +1 (right touchline), from the team's attacking view.
export const FORMATIONS = {
  '4-4-2': [['GK', .02, 0], ['RB', .24, .72], ['CB', .19, .24], ['CB', .19, -.24], ['LB', .24, -.72],
    ['RM', .46, .74], ['CM', .41, .2], ['CM', .41, -.2], ['LM', .46, -.74], ['ST', .62, .16], ['ST', .63, -.16]],
  '4-3-3': [['GK', .02, 0], ['RB', .24, .72], ['CB', .19, .24], ['CB', .19, -.24], ['LB', .24, -.72],
    ['DM', .37, 0], ['CM', .45, .34], ['CM', .45, -.34], ['RW', .64, .72], ['ST', .68, 0], ['LW', .64, -.72]],
  '4-2-3-1': [['GK', .02, 0], ['RB', .24, .72], ['CB', .19, .24], ['CB', .19, -.24], ['LB', .24, -.72],
    ['DM', .36, .2], ['DM', .36, -.2], ['RW', .56, .7], ['AM', .55, 0], ['LW', .56, -.7], ['ST', .68, 0]],
};

export const TEAMS = [
  { id: 'kar', name: 'Karst City', short: 'KAR', ovr: 84, formation: '4-3-3', color: '#c8102e',
    home: { shirt: '#c8102e', alt: '#f4f4f4', trim: '#f4f4f4', shorts: '#f4f4f4', socks: '#c8102e', boots: '#111111', pattern: 'stripes', num: '#111111', numOut: '#ffffff' },
    away: { shirt: '#1a1a1a', alt: '#c8102e', trim: '#c8102e', shorts: '#1a1a1a', socks: '#1a1a1a', boots: '#f2f2f2', pattern: 'plain', num: '#ffffff', numOut: '#c8102e' } },
  { id: 'riv', name: 'Riverside Athletic', short: 'RIV', ovr: 82, formation: '4-2-3-1', color: '#6cabdd',
    home: { shirt: '#6cabdd', alt: '#ffffff', trim: '#ffffff', shorts: '#ffffff', socks: '#6cabdd', boots: '#ffffff', pattern: 'plain', num: '#ffffff', numOut: '#1c2c5b' },
    away: { shirt: '#1c2c5b', alt: '#6cabdd', trim: '#6cabdd', shorts: '#1c2c5b', socks: '#1c2c5b', boots: '#ff5a1f', pattern: 'sash', num: '#ffffff', numOut: '#000000' } },
  { id: 'npu', name: 'Northport United', short: 'NPU', ovr: 80, formation: '4-4-2', color: '#f2b705',
    home: { shirt: '#f2b705', alt: '#111111', trim: '#111111', shorts: '#111111', socks: '#f2b705', boots: '#111111', pattern: 'hoops', num: '#111111', numOut: '#f2b705' },
    away: { shirt: '#ffffff', alt: '#f2b705', trim: '#f2b705', shorts: '#ffffff', socks: '#ffffff', boots: '#111111', pattern: 'plain', num: '#111111', numOut: '#ffffff' } },
  { id: 'gra', name: 'Granite Rovers', short: 'GRA', ovr: 78, formation: '4-4-2', color: '#16803c',
    home: { shirt: '#16803c', alt: '#ffffff', trim: '#ffffff', shorts: '#ffffff', socks: '#16803c', boots: '#111111', pattern: 'halves', num: '#ffffff', numOut: '#0b3d1c' },
    away: { shirt: '#f0e6c8', alt: '#16803c', trim: '#16803c', shorts: '#16803c', socks: '#f0e6c8', boots: '#16803c', pattern: 'plain', num: '#16803c', numOut: '#ffffff' } },
  { id: 'har', name: 'Harbour Wanderers', short: 'HAR', ovr: 81, formation: '4-3-3', color: '#14285a',
    home: { shirt: '#14285a', alt: '#e8e8e8', trim: '#e8e8e8', shorts: '#14285a', socks: '#14285a', boots: '#e8e8e8', pattern: 'sash', num: '#ffffff', numOut: '#000000' },
    away: { shirt: '#e85d2a', alt: '#14285a', trim: '#14285a', shorts: '#e85d2a', socks: '#e85d2a', boots: '#14285a', pattern: 'plain', num: '#14285a', numOut: '#ffffff' } },
  { id: 'ash', name: 'Ashford Royal', short: 'ASH', ovr: 79, formation: '4-2-3-1', color: '#5b2a86',
    home: { shirt: '#5b2a86', alt: '#d4af37', trim: '#d4af37', shorts: '#5b2a86', socks: '#d4af37', boots: '#111111', pattern: 'plain', num: '#d4af37', numOut: '#2a1040' },
    away: { shirt: '#d9d9d9', alt: '#5b2a86', trim: '#5b2a86', shorts: '#5b2a86', socks: '#d9d9d9', boots: '#5b2a86', pattern: 'stripes', num: '#5b2a86', numOut: '#ffffff' } },
];
export const GK_KITS = [
  { shirt: '#2ecc40', alt: '#111111', trim: '#111111', shorts: '#111111', socks: '#2ecc40', boots: '#111111', pattern: 'plain', gloves: '#f5f5f5', longSleeves: true, num: '#111111', numOut: '#ffffff' },
  { shirt: '#ff7a00', alt: '#111111', trim: '#111111', shorts: '#ff7a00', socks: '#ff7a00', boots: '#111111', pattern: 'plain', gloves: '#111111', longSleeves: true, num: '#111111', numOut: '#ffffff' },
  { shirt: '#e6007e', alt: '#111111', trim: '#111111', shorts: '#111111', socks: '#e6007e', boots: '#ffffff', pattern: 'plain', gloves: '#ffffff', longSleeves: true, num: '#ffffff', numOut: '#000000' },
];

const FIRST = ['Adrian', 'Bruno', 'Callum', 'Dario', 'Elias', 'Felix', 'Gabriel', 'Hugo', 'Ivan', 'Jonas', 'Kai', 'Luca', 'Mateo', 'Nico', 'Oscar', 'Pablo', 'Rafael', 'Samir', 'Tomas', 'Victor', 'Yannick', 'Zane', 'Andre', 'Bastian', 'Cedric', 'Dominik', 'Emre', 'Fabian', 'Gustavo', 'Henrik', 'Idris', 'Jules', 'Kofi', 'Lorenzo', 'Milan', 'Noah', 'Owen', 'Pedro', 'Ruben', 'Sander', 'Tiago', 'Ugo', 'Vasco', 'Wesley', 'Xavier', 'Yusuf'];
const LAST = ['Almeida', 'Brandt', 'Castell', 'Duarte', 'Eriksen', 'Ferro', 'Galvan', 'Holm', 'Ibarra', 'Jansen', 'Kovac', 'Lindqvist', 'Moreau', 'Novak', 'Okafor', 'Pires', 'Quinlan', 'Rocha', 'Silva', 'Toure', 'Ulrich', 'Varga', 'Weber', 'Yildiz', 'Zeller', 'Abreu', 'Bakker', 'Colombo', 'Dekker', 'Esposito', 'Fontaine', 'Gruber', 'Hartley', 'Ivanov', 'Jovic', 'Keane', 'Lemaire', 'Marin', 'Navarro', 'Oduya', 'Petrov', 'Romero', 'Sorensen', 'Tanaka', 'Vidal', 'Wallace', 'Zubiri'];
const SKINS = ['#f1c9a5', '#e0b48f', '#c99673', '#a8724f', '#8d5a3b', '#6b4029', '#4f2e1e'];
const HAIRS = ['#1a120c', '#2b1d14', '#4a3020', '#6b4428', '#a3743d', '#d8b46a', '#111111', '#3b2a22'];
const NUMS = { GK: 1, RB: 2, LB: 3, CB: [4, 5], DM: [6, 8], CM: [8, 10], RM: 7, LM: 11, RW: 7, LW: 11, AM: 10, ST: [9, 19] };

function seeded(seed) { return () => { seed |= 0; seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }; }

export function makeSquad(team) {
  const r = seeded(team.id.charCodeAt(0) * 7919 + team.id.charCodeAt(2) * 31);
  const used = new Set();
  return FORMATIONS[team.formation].map(([role, x, z], i) => {
    let n = NUMS[role]; if (Array.isArray(n)) { n = n.find(k => !used.has(k)) ?? (12 + i); } if (used.has(n)) n = 12 + i; used.add(n);
    const base = team.ovr + Math.round((r() - 0.5) * 8);
    const att = role === 'ST' || role.endsWith('W') || role === 'AM', def = role === 'CB' || role.endsWith('B') || role === 'DM';
    const a = k => Math.max(45, Math.min(97, Math.round(base + k + (r() - 0.5) * 10)));
    return {
      role, x, z, num: n,
      name: LAST[Math.floor(r() * LAST.length)], first: FIRST[Math.floor(r() * FIRST.length)],
      ovr: base,
      pace: a(att ? 6 : def ? -4 : 0), shoot: a(att ? 6 : def ? -16 : -4), pass: a(role.includes('M') ? 6 : 0),
      dribble: a(att ? 6 : def ? -10 : 2), defend: a(def ? 8 : att ? -22 : -4), physical: a(role === 'CB' ? 6 : 0),
      keeping: role === 'GK' ? a(4) : 20,
      look: { skin: SKINS[Math.floor(r() * SKINS.length)], hair: HAIRS[Math.floor(r() * HAIRS.length)], hairStyle: Math.floor(r() * 4), beard: r() < 0.3 },
    };
  });
}
