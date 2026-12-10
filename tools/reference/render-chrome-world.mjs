// Renders the reference app itself in Chrome with an OfflineAudioContext: the page's script is
// patched (seeded Math.random streams), tick() is driven by suspend() every 0.1 s of audio time,
// so the native engine run with the same seed and state can be compared sample by sample.
// Usage: node tools/reference/render-chrome-world.mjs <scenario> <seconds> [chrome]
//   scenario: a name from test_data/golden/traces (its seed and state are reused)
// Output: build/renders/<scenario>.chrome.f32 (L then R, float32)

import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import puppeteer from 'puppeteer-core';
import { patchedScript, REFERENCE } from './extract.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '../..');
const [name = 'terminal_default', secondsArg = '60', chrome = 'C:/Program Files/Google/Chrome/Application/chrome.exe'] = process.argv.slice(2);
const seconds = Number(secondsArg), sr = 48000, frames = Math.round(seconds * sr);
const scPath = name.endsWith('.json') ? path.resolve(name) : path.join(root, 'test_data/golden/traces', name + '.json');
const sc = JSON.parse(readFileSync(scPath, 'utf8'));
const outName = sc.scenario || path.basename(name, '.json');

const prelude = `
(() => {
  const mulberry = seed => { let a = seed >>> 0; return () => { a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }; };
  window.__R = mulberry(${sc.diceSeed});
  window.__N = mulberry(0xA17E0001);
  window.__trace = () => {};
  window.__now = 0;
  Object.defineProperty(performance, 'now', { value: () => window.__now, configurable: true });
  const timers = []; let seq = 0;
  window.setTimeout = (fn, ms = 0) => { const id = ++seq; timers.push({ id, at: window.__now + ms, fn }); return id; };
  window.clearTimeout = id => { const i = timers.findIndex(t => t.id === id); if (i >= 0) timers.splice(i, 1); };
  window.__runTimers = () => { for (;;) { timers.sort((a, b) => a.at - b.at || a.id - b.id); if (!timers.length || timers[0].at > window.__now) return; timers.shift().fn(); } };
  window.setInterval = fn => { window.__tick = fn; return 1; };
  window.requestAnimationFrame = () => 0;
  const store = ${JSON.stringify(sc.state ? { 'tdn-v2': sc.state } : {})};
  Object.defineProperty(window, 'localStorage', { value: { getItem: k => (k in store ? store[k] : null), setItem() {} } });
  window.AudioContext = class extends OfflineAudioContext { constructor() { super(2, ${frames}, ${sr}); window.__ctx = this; } };
})();
`;

const html = readFileSync(REFERENCE, 'utf8').replace(/<script>\n[\s\S]*?<\/script>/, () =>
  `<script>${prelude}</script>\n<script>\n${patchedScript()}</script>`);

const browser = await puppeteer.launch({ executablePath: chrome, headless: true });
try {
  const page = await browser.newPage();
  page.on('pageerror', e => console.error('page error:', e.message));
  await page.setContent(html, { waitUntil: 'domcontentloaded' });
  const data = await page.evaluate(async (seconds, sr, bank) => {
    await window.__ref.toggle();
    if (bank) {  // the instrument bank, built before the first tick (the native render does the same)
      window.__ref.buildBank();
      for (let guard = 0; guard < 100000 && (window.__ref.lo.building || !window.__ref.lo.bank); guard++) {
        window.__runTimers();
        await new Promise(r => queueMicrotask(r));
      }
    }
    const c = window.__ctx;
    for (let k = 1; k / 10 < seconds; k++) {
      const t = Math.ceil(k * sr / 10 / 128) * 128 / sr;
      c.suspend(t).then(() => { window.__now = k * 100; window.__runTimers(); window.__tick(); c.resume(); });
    }
    const buf = await c.startRendering();
    const n = buf.length, all = new Float32Array(n * 2);
    all.set(buf.getChannelData(0), 0);
    all.set(buf.getChannelData(1), n);
    let s = '';
    const bytes = new Uint8Array(all.buffer);
    for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
    return btoa(s);
  }, seconds, sr, !!sc.bank);
  const dir = path.join(root, 'build/renders');
  mkdirSync(dir, { recursive: true });
  const file = path.join(dir, outName + '.chrome.f32');
  writeFileSync(file, Buffer.from(data, 'base64'));
  console.log(`render-chrome-world: ${seconds} s of ${outName} -> ${file} (${await browser.version()})`);
} finally {
  await browser.close();
}
