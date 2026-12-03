// Pitch and simulation constants (meters, seconds). +x = attacking direction of
// the home side in the first half; z runs across the pitch; y is up.
export const PITCH = { L: 105, W: 68, halfL: 52.5, halfW: 34 };
export const GOAL = { halfW: 3.66, H: 2.44, depth: 2.0, post: 0.06 };
export const BOX = { depth: 16.5, halfW: 20.16, sixDepth: 5.5, sixHalfW: 9.16, spot: 11, arc: 9.15 };
export const BALL_R = 0.11;
export const SIM_HZ = 120;
export const PLAYER_R = 0.42; // collision radius between players

export const DIFFICULTY = {
  amateur:   { label: 'Amateur',     react: 0.55, pressing: 0.45, accuracy: 0.70, gk: 0.55, tackle: 0.45, speed: 0.90 },
  pro:       { label: 'Professional',react: 0.35, pressing: 0.65, accuracy: 0.82, gk: 0.70, tackle: 0.60, speed: 0.96 },
  worldclass:{ label: 'World Class', react: 0.22, pressing: 0.80, accuracy: 0.90, gk: 0.80, tackle: 0.72, speed: 1.0 },
  legendary: { label: 'Legendary',   react: 0.12, pressing: 0.95, accuracy: 0.96, gk: 0.88, tackle: 0.82, speed: 1.03 },
};

export const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
export const lerp = (a, b, t) => a + (b - a) * t;
export const smooth = t => t * t * (3 - 2 * t);
export const angDiff = (a, b) => { let d = b - a; while (d > Math.PI) d -= 2 * Math.PI; while (d < -Math.PI) d += 2 * Math.PI; return d; };
export const rnd = (a = 0, b = 1) => a + Math.random() * (b - a);
