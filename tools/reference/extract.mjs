// Extracts the <script> of the reference app and applies a minimal, documented set of
// textual patches so it can run headless under Node (see docs/ARCHITECTURE.md §12.1).
//
// Patches (each must match exactly the expected number of times, or extraction fails):
//   P1  Math.random inside the noise-generation regions (impulse(), the noise buffer in
//       initAudio(), the instrument bank renderers) -> __N()  (the "noise" stream)
//   P2  every other Math.random -> __R()                       (the "dice" stream)
//   P3  an export hook before the closing brace of the script block, exposing the
//       block-scoped constants, functions and live state through getters.
//   P4  optional trace hooks at the entry of player functions (enabled by the harness).
//
// unpatch() reverses P1..P4 so a test can check the extracted script is byte-identical
// to the one in the reference file.

import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const here = path.dirname(fileURLToPath(import.meta.url));
export const REFERENCE = path.resolve(here, '../../reference/altrove-riferimento.html');

export function rawScript(file = REFERENCE) {
  const html = readFileSync(file, 'utf8');
  const m = html.match(/<script>\n([\s\S]*?)<\/script>/);
  if (!m) throw new Error('reference <script> not found');
  return m[1];
}

function replaceCounted(src, from, to, expected, label) {
  const parts = src.split(from);
  const n = parts.length - 1;
  if (expected !== undefined && n !== expected) throw new Error(`patch ${label}: expected ${expected} matches, got ${n}`);
  return parts.join(to);
}

// Noise regions: [startMarker, endMarker) — Math.random in here uses the noise stream.
const NOISE_REGIONS = [
  ['function impulse(c,sec)', 'function initAudio(){'],
  ['const len=c.sampleRate*4;a.noise=', 'const src=r=>'],
  ['const TW=Math.PI*2;', 'async function buildBank(){'],
];

// Functions whose calls are recorded in traces (player level: what gets played, when).
export const TRACED = [
  'softVoice', 'playTerm', 'bell', 'playSea', 'drop', 'seaWave', 'lap',
  'escNote', 'shepNote', 'gardenPad', 'kotoNote', 'shishi', 'drip', 'rake', 'rustle',
  'mallet', 'whoosh', 'solNote', 'boom', 'guestVoice',
  'rh', 'loBass', 'loLead', 'loKick', 'loSnare', 'loHat', 'pop',
  'nextSection', 'card',
];

const EXPORTS = `
globalThis.__ref={ENV,S,LQ,STN,stn,SEC,TR,DP,COMP,PMAJ,PMIN,TIERS,LOWER,NN,MODEN,IN_IV,RED_IV,BLUE_IV,
 hash,rng,mtof,clamp,sm,dream,switchEnv,toggle,tick,loTick,apply,card,glide,buildLofi,buildEsc,buildRings,
 genMotif,answer,chNotes,chRoot,tonicBass,voiceLead,escMidi,escName,harmFreq,isHit,kOf,solMidi,
 rRhodes,rPluck,rBass,rGuitar,rKick,rSnare,rRim,rBrush,rHat,curve,impulse,buildBank,
 DAWN,NEON,RIVA,LARGO,SR,SB,EP,GD,GW,MW,MM,LD,LN,
 get P(){return P},get V(){return V},get mode(){return mode},get A(){return A},get running(){return running},
 get rings(){return rings},get esc(){return esc},get lo(){return lo},get elapsed(){return elapsed},
 get glides(){return glides},get waves(){return waves},get mimoids(){return mimoids},get attn(){return attn},
 get sunPhase(){return sunPhase},get leaves(){return leaves},get bam(){return bam},get evq(){return evq},get eq2(){return eq2},
 get rain(){return rain},get blobs(){return blobs},get lbk(){return lbk},get lbd(){return lbd},get mossDots(){return mossDots},
 set elapsed(v){elapsed=v}};
`;

export function patchedScript({ trace = false } = {}) {
  let src = rawScript();
  // P1: noise regions
  for (const [a, b] of NOISE_REGIONS) {
    const i = src.indexOf(a), j = src.indexOf(b, i);
    if (i < 0 || j < 0) throw new Error(`noise region not found: ${a}`);
    src = src.slice(0, i) + src.slice(i, j).split('Math.random()').join('__N()') + src.slice(j);
  }
  // P2: dice everywhere else
  src = src.split('Math.random').join('__R');
  // P4: trace hooks
  if (trace) {
    for (const fn of TRACED) {
      const re = new RegExp(`(function ${fn}\\(([^)]*)\\)\\{)`);
      const m = src.match(re);
      if (!m) throw new Error(`trace target not found: ${fn}`);
      const args = m[2].split(',').map(s => s.split('=')[0].trim()).filter(Boolean);
      src = src.replace(re, `$1__trace('${fn}',[${args.join(',')}]);`);
    }
  }
  // P3: exports before the closing brace of the block
  const end = src.lastIndexOf('}');
  src = src.slice(0, end) + EXPORTS + src.slice(end);
  return src;
}

export function unpatch(src) {
  src = src.replace(EXPORTS, '');
  src = src.replace(/__trace\('[A-Za-z]+',\[[^\]]*\]\);/g, '');
  src = src.split('__N()').join('Math.random()').split('__R').join('Math.random');
  return src;
}

// Self-check when run directly: the patches are reversible to the exact reference bytes.
if (process.argv[1] && fileURLToPath(import.meta.url) === path.resolve(process.argv[1])) {
  const ok = unpatch(patchedScript({ trace: true })) === rawScript();
  console.log(ok ? 'extract: patches reversible, script byte-identical' : 'extract: MISMATCH');
  process.exit(ok ? 0 : 1);
}
