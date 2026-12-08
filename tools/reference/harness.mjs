// Runs the reference script headless in a Node vm context with a virtual clock.
//
// Clock model (mirrored exactly by the native engine, see docs/ARCHITECTURE.md §3.1):
//   tick k happens at wall time  now_k = (k*100)/1000 seconds (performance.now in ms = k*100)
//   audio currentTime at tick k   = ceil(k*sr/10 / 128) * 128 / sr   (first quantum boundary)
// Math.random is split into two mulberry32 streams: dice (__R) and noise (__N).

import vm from 'node:vm';
import { patchedScript } from './extract.mjs';
import { FakeAudioContext, describe, labelStaticNodes } from './fake-webaudio.mjs';

export function mulberry32(seed) {
  let a = seed >>> 0;
  return () => { a = a + 0x6D2B79F5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
}

function makeElement() {
  const el = {
    value: '', textContent: '', innerHTML: '', hidden: false, checked: false, dataset: {},
    style: { setProperty() {} },
    classList: { _s: new Set(), add(c) { this._s.add(c); }, remove(c) { this._s.delete(c); }, toggle(c, on) { on ? this._s.add(c) : this._s.delete(c); }, contains(c) { return this._s.has(c); } },
    setAttribute() {}, addEventListener() {}, closest() { return null; },
    getBoundingClientRect() { return { left: 0, top: 0, width: 400, height: 700 }; },
    getContext() { return fake2d(); },
    width: 0, height: 0,
  };
  return el;
}

function fake2d() {
  const grad = { addColorStop() {} };
  return new Proxy({}, {
    get(t, k) {
      if (k === 'createLinearGradient' || k === 'createRadialGradient') return () => grad;
      if (k in t) return t[k];
      return () => {};
    },
    set(t, k, v) { t[k] = v; return true; },
  });
}

export function createHarness({ sr = 48000, diceSeed = 1, noiseSeed = 0xA17E0001, trace = false, storage = null } = {}) {
  const dice = mulberry32(diceSeed), noise = mulberry32(noiseSeed);
  const elements = new Map();
  const timers = []; let timerSeq = 0;
  let nowMs = 0; let tickFn = null;
  const log = [];
  const store = new Map(storage ? Object.entries(storage) : []);
  const state = { k: 0 };
  let ctxRef = null;

  const sandbox = {
    __R: dice, __N: noise,
    __trace: (fn, args) => log.push({ k: state.k, fn, args: args.map(describe) }),
    console, Math, JSON, Promise, Float32Array, Float64Array, Array, Object, String, Number, Set, Map, Error, isFinite, RegExp,
    document: {
      querySelector(s) { if (!elements.has(s)) elements.set(s, makeElement()); return elements.get(s); },
      querySelectorAll() { return []; },
      activeElement: null,
    },
    localStorage: { getItem: k => store.has(k) ? store.get(k) : null, setItem: (k, v) => store.set(k, String(v)) },
    matchMedia: () => ({ matches: false }),
    ResizeObserver: class { observe() {} },
    requestAnimationFrame: () => 0,
    addEventListener() {},
    devicePixelRatio: 1,
    performance: { now: () => nowMs },
    setInterval: (fn) => { tickFn = fn; return 1; },
    setTimeout: (fn, ms = 0) => { const id = ++timerSeq; timers.push({ id, at: nowMs + ms, fn }); return id; },
    clearTimeout: (id) => { const i = timers.findIndex(t => t.id === id); if (i >= 0) timers.splice(i, 1); },
  };
  sandbox.window = sandbox;
  sandbox.AudioContext = class extends FakeAudioContext { constructor() { super(sr); ctxRef = this; } };
  vm.createContext(sandbox);
  vm.runInContext(patchedScript({ trace }), sandbox, { filename: 'altrove-riferimento.js' });
  const ref = sandbox.__ref;

  const audioTimeAt = k => Math.ceil(k * sr / 10 / 128) * 128 / sr;

  function runTimers() {
    for (;;) {
      timers.sort((a, b) => a.at - b.at || a.id - b.id);
      if (!timers.length || timers[0].at > nowMs) return;
      const t = timers.shift(); t.fn();
    }
  }

  // Advance n ticks of 100 ms: virtual wall clock, audio clock, due timers, then tick().
  function step(n = 1) {
    for (let i = 0; i < n; i++) {
      state.k++;
      nowMs = state.k * 100;
      if (ctxRef) ctxRef.currentTime = audioTimeAt(state.k);
      runTimers();
      tickFn();
    }
  }

  // Start audio the way a click on "Avvia" does, with the instrument bank already built.
  async function start({ bank = true } = {}) {
    await ref.toggle();
    labelStaticNodes(ref.A);
    if (bank) await buildBankNow();
  }

  async function buildBankNow() {
    // buildBank() is async and yields with setTimeout(…,0); drain those yields without moving the clock.
    const lo = ref.lo;
    const p = ref.buildBank();
    for (let guard = 0; guard < 10000 && (lo.building || !lo.bank); guard++) {
      await new Promise(r => setImmediate(r));
      const due = timers.filter(t => t.at <= nowMs);
      for (const t of due) { timers.splice(timers.indexOf(t), 1); t.fn(); }
    }
    await p;
  }

  return { ref, sandbox, step, start, log, store, get k() { return state.k; }, audioTimeAt, dice, noise, get ctx() { return ctxRef; } };
}
