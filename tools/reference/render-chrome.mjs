// Renders the Web Audio test graphs in webaudio-cases.json with Chrome's OfflineAudioContext.
// Output: test_data/golden/webaudio/<case>.f32 (left channel then right channel, float32 LE)
// plus test_data/golden/webaudio/chrome.json (Chrome version, frame counts).
// Usage: node tools/reference/render-chrome.mjs [path-to-chrome]

import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import puppeteer from 'puppeteer-core';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '../..');
const outDir = path.join(root, 'test_data/golden/webaudio');
mkdirSync(outDir, { recursive: true });
const spec = JSON.parse(readFileSync(path.join(here, 'webaudio-cases.json'), 'utf8'));
const chrome = process.argv[2] || 'C:/Program Files/Google/Chrome/Application/chrome.exe';

// Runs inside the page.
async function renderAll(spec) {
  const mulberry = seed => { let a = seed >>> 0; return () => { a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; }; };
  const makeBuffer = (c, b) => {
    const rand = mulberry(b.seed);
    if (b.kind === 'noise') {
      const sr = b.sampleRate || c.sampleRate, len = Math.floor(sr * b.seconds), buf = c.createBuffer(b.channels, len, sr);
      for (let ch = 0; ch < b.channels; ch++) { const d = buf.getChannelData(ch); for (let i = 0; i < len; i++) d[i] = rand() * 2 - 1; }
      return buf;
    }
    if (b.kind === 'impulse') {  // the reference impulse() (L289) with a seeded random
      const len = Math.floor(c.sampleRate * b.seconds), buf = c.createBuffer(2, len, c.sampleRate);
      for (let ch = 0; ch < 2; ch++) { const d = buf.getChannelData(ch); let lp = 0, e = 0; const att = c.sampleRate * .012;
        for (let i = 0; i < len; i++) { const t = i / len; lp += ((rand() * 2 - 1) - lp) * (.45 - .33 * t); const v = lp * Math.pow(1 - t, 2.4) * (i < att ? i / att : 1); d[i] = v; e += v * v }
        const s = 1 / Math.sqrt(e || 1); for (let i = 0; i < len; i++) d[i] *= s }
      return buf;
    }
    throw new Error('buffer kind ' + b.kind);
  };
  const makeCurve = cv => {
    const c = new Float32Array(cv.n);
    for (let i = 0; i < cv.n; i++) { const x = i / (cv.n - 1) * 2 - 1; c[i] = Math.tanh(cv.k * x) / cv.k; }
    return c;
  };
  const out = {};
  for (const cs of spec.cases) {
    const sr = spec.sampleRate, frames = Math.round(cs.duration * sr);
    const c = new OfflineAudioContext(2, frames, sr);
    const N = { dest: c.destination };
    for (const n of cs.nodes) {
      let node;
      switch (n.type) {
        case 'osc': node = c.createOscillator(); node.type = n.wave; node.frequency.value = n.frequency; if (n.detune) node.detune.value = n.detune; break;
        case 'gain': node = c.createGain(); node.gain.value = n.gain; break;
        case 'biquad': node = c.createBiquadFilter(); node.type = n.filter; node.frequency.value = n.frequency; if (n.Q != null) node.Q.value = n.Q; if (n.gain != null) node.gain.value = n.gain; break;
        case 'panner': node = c.createStereoPanner(); node.pan.value = n.pan; break;
        case 'buffer': node = c.createBufferSource(); node.buffer = makeBuffer(c, n.buffer); node.loop = !!n.loop; if (n.playbackRate != null) node.playbackRate.value = n.playbackRate; if (n.detune != null) node.detune.value = n.detune; break;
        case 'delay': node = c.createDelay(n.max); node.delayTime.value = n.delayTime; break;
        case 'shaper': node = c.createWaveShaper(); node.curve = makeCurve(n.curve); break;
        case 'conv': node = c.createConvolver(); node.buffer = makeBuffer(c, n.buffer); break;
        case 'comp': node = c.createDynamicsCompressor(); node.threshold.value = n.threshold; node.ratio.value = n.ratio; node.attack.value = n.attack; node.release.value = n.release; break;
        default: throw new Error('node type ' + n.type);
      }
      for (const [param, events] of Object.entries(n.auto || {})) {
        const p = node[param];
        for (const [op, v, t, tau] of events) {
          if (op === 'set') p.setValueAtTime(v, t);
          else if (op === 'lin') p.linearRampToValueAtTime(v, t);
          else if (op === 'exp') p.exponentialRampToValueAtTime(v, t);
          else if (op === 'target') p.setTargetAtTime(v, t, tau);
          else if (op === 'cancel') p.cancelScheduledValues(v);
        }
      }
      N[n.id] = node;
    }
    for (const [a, b] of cs.edges) {
      const [id, param] = b.split('.');
      N[a].connect(param ? N[id][param] : N[id]);
    }
    for (const n of cs.nodes) {
      if (n.start != null) (n.type === 'buffer' ? N[n.id].start(n.start, n.offset || 0) : N[n.id].start(n.start));
      if (n.stop != null) N[n.id].stop(n.stop);
    }
    const buf = await c.startRendering();
    const all = new Float32Array(frames * 2);
    all.set(buf.getChannelData(0), 0);
    all.set(buf.getChannelData(1), frames);
    let s = '';
    const bytes = new Uint8Array(all.buffer);
    for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
    out[cs.name] = { frames, data: btoa(s) };
  }
  return { ua: navigator.userAgent, out };
}

const browser = await puppeteer.launch({ executablePath: chrome, headless: true, args: ['--autoplay-policy=no-user-gesture-required'] });
try {
  const page = await browser.newPage();
  await page.goto('about:blank');
  const { ua, out } = await page.evaluate(renderAll, spec);
  const index = { chrome: ua, version: await browser.version(), sampleRate: spec.sampleRate, cases: {} };
  for (const [name, { frames, data }] of Object.entries(out)) {
    writeFileSync(path.join(outDir, name + '.f32'), Buffer.from(data, 'base64'));
    index.cases[name] = { frames };
  }
  writeFileSync(path.join(outDir, 'chrome.json'), JSON.stringify(index, null, 1));
  console.log(`render-chrome: ${Object.keys(out).length} cases from ${index.version} written to ${outDir}`);
} finally {
  await browser.close();
}
