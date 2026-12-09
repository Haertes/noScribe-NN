// Aether Versio – AudioWorklet that runs the WebAssembly build of the DSP core
// (the same C++ engine as the firmware) on the browser's audio thread.
class AetherProcessor extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const o = options.processorOptions;
    const mod = o.module instanceof WebAssembly.Module ? o.module : new WebAssembly.Module(o.wasm);
    this.ex = new WebAssembly.Instance(mod, {}).exports;
    this.ok = this.ex.av_init(sampleRate) === 1;
    this.bind();
    this.peakL = 0;
    this.peakR = 0;
    this.agcMin = 1;
    this.limMin = 1;
    this.frames = 0;
    this.port.onmessage = (e) => {
      const d = e.data;
      if (d.type === 'set') this.ex.av_set(d.id, d.v);
      else if (d.type === 'reset') this.ex.av_init(sampleRate);
    };
    this.port.postMessage({ type: 'ready', ok: this.ok, sampleRate });
  }

  bind() {
    const b = this.ex.memory.buffer;
    this.buf = b;
    this.il = new Float32Array(b, this.ex.av_in_l(), 128);
    this.ir = new Float32Array(b, this.ex.av_in_r(), 128);
    this.ol = new Float32Array(b, this.ex.av_out_l(), 128);
    this.or = new Float32Array(b, this.ex.av_out_r(), 128);
  }

  process(inputs, outputs) {
    if (this.ex.memory.buffer !== this.buf) this.bind();
    const inp = inputs[0] || [];
    const out = outputs[0];
    const a = inp[0];
    const b = inp[1] || inp[0];
    const n = out[0].length;
    // Two chunks of 64: control rate 750 Hz, close to the module's 1 kHz.
    for (let off = 0; off < n; off += 64) {
      const m = Math.min(64, n - off);
      for (let i = 0; i < m; i++) {
        this.il[i] = a ? a[off + i] : 0;
        this.ir[i] = b ? b[off + i] : 0;
      }
      this.ex.av_process(m);
      const L = out[0];
      const R = out[1] || out[0];
      for (let i = 0; i < m; i++) {
        L[off + i] = this.ol[i];
        R[off + i] = this.or[i];
      }
      this.peakL = Math.max(this.peakL, this.ex.av_tele(0));
      this.peakR = Math.max(this.peakR, this.ex.av_tele(1));
      this.agcMin = Math.min(this.agcMin, this.ex.av_tele(3));
      this.limMin = Math.min(this.limMin, this.ex.av_tele(8));
    }
    this.frames += n;
    if (this.frames >= 1536) {
      this.port.postMessage({
        type: 'tele',
        peak: [this.peakL, this.peakR],
        t60: this.ex.av_tele(2),
        t60hf: this.ex.av_tele(7),
        agc: this.agcMin,
        lim: this.limMin,
        faults: this.ex.av_tele(5),
        recovering: this.ex.av_tele(6) > 0.5,
        modKind: this.ex.av_tele(9),
        modAmount: this.ex.av_tele(10),
        shimmer: this.ex.av_tele(11),
        modSignal: this.ex.av_tele(12),
        modLed: this.ex.av_tele(13),
        rev: this.ex.av_tele(14),
        revPhase: this.ex.av_tele(15),
      });
      this.frames = 0;
      this.peakL = this.peakR = 0;
      this.agcMin = 1;
      this.limMin = 1;
    }
    return true;
  }
}

registerProcessor('aether', AetherProcessor);
