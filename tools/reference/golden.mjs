// Generates level-A golden data (exact, seed-derived values) from the reference itself.
// Output: test_data/golden/hash_rng.json, test_data/golden/dreams.json
// Usage: node tools/reference/golden.mjs

import { writeFileSync, mkdirSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createHarness } from './harness.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const out = path.join(root, 'test_data/golden');
mkdirSync(out, { recursive: true });

export const WORDS = [
  'tè alla finestra', "terminal all'alba", 'risacca di luna', "giardino d'estate", 'cerchio paziente',
  'acero rosso', 'strano anello', 'sogno', 'ricordo', '', '  Città ÀÈÌ  ', '🌙 luna', 'İstanbul', 'Straße', 'ΟΔΟΣ ΣΑ',
  'una parola molto lunga che arriva quasi ai sessanta caratteri',
];
const OFFSETS = [0, 7, 11, 23, 41, 53];
const N = 16;

const h = createHarness();
const r = h.ref;
const units = s => [...Array(s.length)].map((_, i) => s.charCodeAt(i));
const seq = (seed, n) => { const g = r.rng(seed); return [...Array(n)].map(() => g()); };

const hashRng = {
  note: 'Generated from reference/altrove-riferimento.html by tools/reference/golden.mjs. Do not edit.',
  words: WORDS.map(w => {
    const norm = (w || 'sogno').trim().toLowerCase();
    const hs = r.hash(norm);
    return {
      word: w, utf16: units(w), normalized: norm, normalizedUtf16: units(norm),
      hashRaw: r.hash(w), hash: hs,
      rng: Object.fromEntries(OFFSETS.map(o => [String(o), seq(hs + o, N)])),
    };
  }),
  fixedStreams: { '7': seq(7, 64), '31': seq(31, 64) },
  edge: [0, 1, 0xFFFFFFFF, 0x80000000, 4294967296 + 5].map(s => ({ seed: s, rng: seq(s, 8) })),
};
writeFileSync(path.join(out, 'hash_rng.json'), JSON.stringify(hashRng, null, 1));

// Dreams: everything dream() derives from the seed, per environment.
const ENVS = ['terminal', 'mare', 'solaris', 'mandala', 'giardino', 'escher', 'lofi'];
const pick = (o, ks) => Object.fromEntries(ks.map(k => [k, o[k]]));
const dreams = { note: hashRng.note, envs: {} };
for (const env of ENVS) {
  if (r.S.env !== env) r.switchEnv(env);
  const list = [];
  for (const w of WORDS.slice(0, 9).concat(['  Città ÀÈÌ  ', '🌙 luna'])) {
    r.P.seed = w; r.dream();
    const E = r.ENV[env], d = { seed: w, modeIndex: E.modes.indexOf(r.mode) };
    d.V = r.V.map(v => pick(v, ['period', 'pos', 'note', 'pan', 'bell', 'bx', 'bp', 'sr', 'deg', 'oct']));
    if (env === 'escher') d.esc = { pcs: [...r.esc.pcs], mi: r.esc.mi, motif: [...r.esc.motif], name: r.escName() };
    if (env === 'mandala') d.rings = r.rings.map(g => pick(g, ['M', 'd', 'rot', 'ang0', 'stepBase', 'hs', 'pan']));
    if (env === 'lofi') {
      const lo = r.lo;
      d.lofi = {
        key: lo.key, minor: lo.minor, scale: lo.scale, stable: lo.stable, melBase: lo.melBase, tonic: lo.tonic,
        progs: lo.progs, simple: lo.simple, dB: lo.dB, hrB: lo.hrB,
        mot: Object.fromEntries(Object.entries(lo.mot).map(([k, M]) => [k, M.map(n => pick(n, ['s', 'deg', 'imp', 'dur', 'rank']))])),
        srng: [...Array(8)].map(() => lo.srng()),
      };
    }
    list.push(d);
  }
  dreams.envs[env] = list;
}
writeFileSync(path.join(out, 'dreams.json'), JSON.stringify(dreams, null, 1));
console.log('golden: hash_rng.json, dreams.json written to', out);
