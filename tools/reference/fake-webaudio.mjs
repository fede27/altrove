// A Web Audio stand-in that accepts every call the reference makes and renders nothing.
// It keeps just enough state for the reference logic to run (param .value, buffers,
// currentTime set by the harness) and labels nodes so traces can name them.

let nextId = 1;

class FakeParam {
  constructor(v = 0) { this.value = v; this.defaultValue = v; }
  setValueAtTime(v) { return this; }
  linearRampToValueAtTime() { return this; }
  exponentialRampToValueAtTime() { return this; }
  setTargetAtTime() { return this; }
  cancelScheduledValues() { return this; }
}

class FakeNode {
  constructor(ctx, kind, params = {}) {
    this.context = ctx; this.kind = kind; this.__id = nextId++; this.__name = null;
    for (const [k, v] of Object.entries(params)) this[k] = new FakeParam(v);
  }
  connect(t) { return t; }
  disconnect() {}
  start() {} stop() {}
}

class FakeBuffer {
  constructor(ch, len, sr) {
    this.numberOfChannels = ch; this.length = len; this.sampleRate = sr; this.duration = len / sr;
    this.__d = [...Array(ch)].map(() => new Float32Array(len));
  }
  getChannelData(i) { return this.__d[i]; }
  copyToChannel(src, i) { this.__d[i].set(src); }
}

export class FakeAudioContext {
  constructor(sr = 48000) { this.sampleRate = sr; this.currentTime = 0; this.destination = new FakeNode(this, 'destination'); this.state = 'running'; }
  resume() { return Promise.resolve(); }
  createGain() { return new FakeNode(this, 'gain', { gain: 1 }); }
  createBiquadFilter() { const n = new FakeNode(this, 'biquad', { frequency: 350, Q: 1, gain: 0, detune: 0 }); n.type = 'lowpass'; return n; }
  createOscillator() { const n = new FakeNode(this, 'osc', { frequency: 440, detune: 0 }); n.type = 'sine'; return n; }
  createConvolver() { const n = new FakeNode(this, 'convolver'); n.buffer = null; n.normalize = true; return n; }
  createDelay(max = 1) { const n = new FakeNode(this, 'delay', { delayTime: 0 }); n.maxDelayTime = max; return n; }
  createWaveShaper() { const n = new FakeNode(this, 'shaper'); n.curve = null; n.oversample = 'none'; return n; }
  createDynamicsCompressor() { return new FakeNode(this, 'comp', { threshold: -24, knee: 30, ratio: 12, attack: .003, release: .25 }); }
  createStereoPanner() { return new FakeNode(this, 'panner', { pan: 0 }); }
  createBufferSource() { const n = new FakeNode(this, 'bufsrc', { playbackRate: 1, detune: 0 }); n.buffer = null; n.loop = false; return n; }
  createBuffer(ch, len, sr) { return new FakeBuffer(ch, len, sr); }
}

// Serialises trace arguments: numbers as-is, nodes by their label.
export function describe(v) {
  if (v instanceof FakeNode) {
    if (v.__name) return '@' + v.__name;
    if (v.kind === 'panner') return { pan: v.pan.value };
    return '#' + v.kind;
  }
  if (v instanceof FakeBuffer) return '#buffer';
  if (typeof v === 'function') return '#fn';
  if (v && typeof v === 'object') {  // plain data (an orbit of V): copy it as it is at call time
    const o = {};
    for (const [k, x] of Object.entries(v)) if (typeof x === 'number' || typeof x === 'boolean') o[k] = x;
    return o;
  }
  return v;
}

export function labelStaticNodes(A) {
  for (const [k, v] of Object.entries(A)) if (v instanceof FakeNode && !v.__name) v.__name = k;
}
