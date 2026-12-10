// Level B golden traces (ARCHITECTURE §1, §12): the reference runs headless with Math.random
// replaced by a seeded stream; every player call is recorded as flat numbers. The native world,
// driven with the same seed and state, must produce the same calls.
// Output: test_data/golden/traces/<scenario>.json and index.json
// Usage: node tools/reference/trace.mjs [name-filter]

import { writeFileSync, mkdirSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createHarness } from './harness.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const out = path.join(root, 'test_data/golden/traces');
mkdirSync(out, { recursive: true });

const b = x => (x ? 1 : 0);
// Flat numeric arguments per traced function (the native TraceSink uses the same layout).
const FLAT = {
  playTerm: ([v, t]) => [v.note, v.pan, b(v.bell), t],
  softVoice: ([fr, t, lvl, det, o, deep]) => [fr, t, lvl, det, o.pan, b(deep)],
  bell: ([fr, t, lvl, o]) => [fr, t, lvl, o.pan],
  drop: ([t, o]) => [t, o === '@lAir' ? 1 : 0],
  card: () => [],
  playSea: ([v, t]) => [v.note, v.pan, t],
  seaWave: ([t, D, size]) => [t, D, size],
  lap: ([t]) => [t],
  escNote: ([midi, t, lvl, w, fig]) => [midi, t, lvl, w, b(fig)],
  shepNote: ([sd]) => [sd],
  gardenPad: ([v, t]) => [v.note, v.pan, t],
  kotoNote: ([midi, t, bend, pan]) => [midi, t, bend, pan.pan],
  shishi: ([t, pitch]) => [t, pitch],
  drip: ([t]) => [t],
  rake: ([t]) => [t],
  rustle: ([t]) => [t],
  mallet: ([fr, t, lvl, pan]) => [fr, t, lvl, pan],
  whoosh: () => [],
  solNote: ([midi, t, pan, lvl, blue]) => [midi, t, pan.pan, lvl, b(blue)],
  boom: ([t, lvl]) => [t, lvl],
  guestVoice: ([plan, t]) => [plan.d, plan.total, t],
  rh: ([m, t, dur, vel, att, amp]) => [m, t, dur, vel, att, amp ?? 1],
  loBass: ([m, t, dur, v, att]) => [m, t, dur, v, att],
  loLead: ([m, t, dur, v, att, pan]) => [m, t, dur, v, att, pan],
  loKick: ([t, v, soft]) => [t, v, soft],
  loSnare: ([t, v, m]) => [t, v, m],
  loHat: ([t, v]) => [t, v],
  pop: ([t, v]) => [t, v],
  nextSection: ([t, d, sd]) => [t, d, sd],
};

// Ticks for n bars of lo-fi at a fixed depth (one bar = 16 sixteenths of 60/(76-28d)/4 s).
const lofiTicks = (d, bars) => Math.ceil(bars * 240 / (76 - 28 * d) * 10) + 20;

export const SCENARIOS = [
  { name: 'terminal_default', seed: 1234, ticks: 6000, state: null },
  {
    name: 'terminal_rain_wind_session', seed: 99, ticks: 15200,
    state: { env: 'terminal', session: 25, e: { terminal: { axis: .5, fog: .2, rain: .8, umid: .9, wind: .7, slow: .3, seed: 'pioggia sul distretto' } } },
  },
  {
    name: 'terminal_neon_worn', seed: 7, ticks: 4000,
    state: { env: 'terminal', age: .5, aging: false, e: { terminal: { axis: .99, rain: .55, wind: .2, slow: .7, umid: .4 } } },
  },
  { name: 'mare_default', seed: 11, ticks: 6000, state: { env: 'mare' } },
  { name: 'mare_storm_open_water', seed: 12, ticks: 6000, state: { env: 'mare', e: { mare: { axis: .85, waves: .95, lap: .8, wind: .7, slow: .2, seed: 'mare grosso' } } } },
  { name: 'solaris_default', seed: 21, ticks: 9000, state: { env: 'solaris' } },
  {
    name: 'solaris_blue_memory', seed: 22, ticks: 9000,
    state: { env: 'solaris', session: 25, e: { solaris: { axis: .8, cycle: false, memory: .95, mimo: .9, plasma: .8, wind: .6, seed: 'Città di Luna 🌙' } } },
  },
  { name: 'mandala_default', seed: 31, ticks: 6000, state: { env: 'mandala' } },
  { name: 'mandala_dense_bright', seed: 32, ticks: 6000, state: { env: 'mandala', session: 0, e: { mandala: { axis: .8, dens: .9, rings: 1, pure: .2, sym: .9, slow: .2, seed: 'cerchio veloce' } } } },
  { name: 'giardino_default', seed: 41, ticks: 9000, state: { env: 'giardino' } },
  { name: 'giardino_rain_koto', seed: 42, ticks: 9000, state: { env: 'giardino', e: { giardino: { axis: .2, ma: .2, water: .9, koto: .95, wind: .9, rain: .7, seed: 'pioggia sul muschio' } } } },
  { name: 'escher_default', seed: 51, ticks: 6000, state: { env: 'escher' } },
  { name: 'escher_rising_canon', seed: 52, ticks: 6000, state: { env: 'escher', e: { escher: { axis: .85, meta: .95, canon: .95, vert: .9, amb: .9, slow: .2, seed: 'scala infinita' } } } },
  { name: 'escher_falling', seed: 53, ticks: 6000, state: { env: 'escher', e: { escher: { axis: .1, meta: .7, canon: .3, seed: 'discesa' } } } },
];
// The lo-fi composer: 500 bars at each station's depth (plus the Marea), two seeds each, then a descent.
for (const [si, seed] of [[0, 61], [1, 62]]) {
  const word = si ? 'pioggia lenta' : null;
  for (const d of [.02, .26, .5, .74, .98]) {
    SCENARIOS.push({
      name: `lofi_s${si}_d${String(d).replace('.', '')}`, seed: seed * 100 + Math.round(d * 100), ticks: lofiTicks(d, 500), bank: true, compact: true,
      state: { env: 'lofi', desc: 0, e: { lofi: { axis: d, ...(word ? { seed: word, swing: .8, vinyl: .9, rain: .7 } : {}) } } },
    });
  }
}
SCENARIOS.push({ name: 'lofi_descent_20min', seed: 70, ticks: 13500, bank: true, compact: true, state: { env: 'lofi', desc: 20, e: { lofi: { axis: .02 } } } });

const filter = process.argv[2];
const index = [];
for (const sc of SCENARIOS) {
  index.push(sc.name);
  if (filter && !sc.name.includes(filter)) continue;
  const storage = sc.state ? { 'tdn-v2': JSON.stringify(sc.state) } : null;
  const h = createHarness({ trace: true, diceSeed: sc.seed, storage });
  const r = h.ref;
  const norm = s => (s || 'sogno').trim().toLowerCase();
  const hashes = Object.keys(r.ENV).map(e => r.hash(norm(r.S.e[e].seed)));
  // guestPlan() input as JS sees it: the lowercase solaris seed and which code points are letters.
  const w = (r.S.e.solaris.seed || 'ricordo').toLowerCase();
  let lo = 0, hi = 0;
  [...w].forEach((ch, i) => { if (/\p{L}/u.test(ch)) { if (i < 32) lo |= 1 << i; else if (i < 64) hi |= 1 << (i - 32); } });
  const guest = { text: [...Array(w.length)].map((_, i) => w.charCodeAt(i)), lo: lo | 0, hi: hi | 0 };
  await h.start({ bank: !!sc.bank });
  h.step(sc.ticks);
  const calls = h.log.filter(c => c.fn in FLAT).map(c => [c.k, c.fn, FLAT[c.fn](c.args)]);
  const result = {
    note: 'Generated by tools/reference/trace.mjs from the reference. Do not edit.',
    scenario: sc.name, diceSeed: sc.seed, ticks: sc.ticks, bank: !!sc.bank,
    state: sc.state ? JSON.stringify(sc.state) : '', seedHashes: hashes, guest,
    final: { elapsed: r.elapsed, running: r.running, age: r.S.age, env: r.S.env, params: r.S.e[r.S.env] },
    calls,
  };
  // Compact scenarios keep 12 significant digits (the native comparison allows 1e-9 relative).
  const json = sc.compact ? JSON.stringify(result, (k, v) => (typeof v === 'number' && !Number.isInteger(v) ? +v.toPrecision(12) : v)) : JSON.stringify(result);
  writeFileSync(path.join(out, sc.name + '.json'), json);
  const count = {};
  for (const c of calls) count[c[1]] = (count[c[1]] || 0) + 1;
  console.log(sc.name, (json.length / 1e6).toFixed(2) + ' MB', JSON.stringify(count), 'running', r.running);
}
writeFileSync(path.join(out, 'index.json'), JSON.stringify(index));
