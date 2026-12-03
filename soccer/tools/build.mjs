// Copies the static game into ../dist/soccer for GitHub Pages.
import fs from 'node:fs';
const OUT = '../dist/soccer';
fs.rmSync(OUT, { recursive: true, force: true });
for (const p of ['index.html', 'src', 'assets', 'vendor']) fs.cpSync(p, `${OUT}/${p}`, { recursive: true });
console.log('built', OUT);
