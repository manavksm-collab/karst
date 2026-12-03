// Copies three.js and the addon modules the game imports (resolving their
// relative imports recursively) into vendor/, so the game runs from static files.
import fs from 'node:fs';
import path from 'node:path';
const SRC = 'node_modules/three', DST = 'vendor/three';
const entry = ['build/three.module.js', 'build/three.core.js', 'examples/jsm/postprocessing/EffectComposer.js', 'examples/jsm/postprocessing/RenderPass.js', 'examples/jsm/postprocessing/UnrealBloomPass.js', 'examples/jsm/postprocessing/OutputPass.js'];
const seen = new Set();
function copy(rel) {
  if (seen.has(rel) || !fs.existsSync(path.join(SRC, rel))) return; seen.add(rel);
  const text = fs.readFileSync(path.join(SRC, rel), 'utf8');
  fs.mkdirSync(path.dirname(path.join(DST, rel)), { recursive: true });
  fs.writeFileSync(path.join(DST, rel), text);
  for (const m of text.matchAll(/(?:import|export)[^'"]*from\s*['"](\.{1,2}\/[^'"]+)['"]/g)) copy(path.posix.join(path.posix.dirname(rel), m[1]));
}
entry.forEach(copy);
fs.copyFileSync(path.join(SRC, 'LICENSE'), path.join(DST, 'LICENSE'));
console.log('vendored', seen.size, 'files');
