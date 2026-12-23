// The browser build's sound output, put before the program (--pre-js). The mixer runs on the page's thread, there is no other; an
// AudioWorklet plays what it made from a queue, so that a busy page is heard only once the queue is empty. The worklet says
// some 90 times a second how much it has taken, and that message is what fills the queue up again. (SDL's driver has the audio system ask the
// page for each 43 ms when it needs them: whatever held the page up longer than that was a gap.)
Module['lr2Sound'] = (() => {
  const PLAYER = `registerProcessor('lr2-sound', class extends AudioWorkletProcessor {
    constructor() {
      super();
      this.blocks = []; this.at = 0; this.have = 0; this.taken = 0; this.calls = 0;
      this.gain = 0; this.last = [0, 0]; this.starved = 0; this.playing = false;
      this.port.onmessage = ({ data }) => {
        if (data) { this.blocks.push(data); this.have += data.length / 2; return; }
        this.taken += this.have; // closed: what is left is dropped
        this.blocks = []; this.at = this.have = 0; this.playing = false;
      };
    }
    process(inputs, outputs) {
      const [left, right] = outputs[0];
      for (let i = 0; i < left.length; i++) {
        if (this.have) { // back in within 3 ms after a gap: a step would click
          const block = this.blocks[0];
          this.gain = Math.min(1, this.gain + 1 / 128);
          this.last = [block[this.at], block[this.at + 1]];
          left[i] = this.last[0] * this.gain;
          right[i] = this.last[1] * this.gain;
          this.at += 2; this.have--; this.taken++;
          if (this.at === block.length) { this.blocks.shift(); this.at = 0; }
          if (this.starved) { this.port.postMessage({ gap: this.starved }); this.starved = 0; }
          this.playing = true;
        } else { // and out
          this.gain = Math.max(0, this.gain - 1 / 128);
          left[i] = this.last[0] * this.gain;
          right[i] = this.last[1] * this.gain;
          if (this.playing) this.starved++;
        }
      }
      if (++this.calls % 4 === 0) this.port.postMessage({ taken: this.taken });
      return true;
    }
  });`;
  const START = 0.06, MOST = 0.2; // seconds in the queue: at first, and what gaps can raise it to
  const s = { context: null, node: null, open: false, sent: 0, taken: 0, target: START, gaps: 0, gapSeconds: 0, mixMs: 0 };
  let lowest = Infinity, looked = 0; // the queue at its emptiest since then
  let clock = 0; // while nothing can be heard: up to when the sound has gone on

  function mix(frames, listen) {
    const from = performance.now();
    while (frames > 0) {
      const some = Math.min(frames, 2048);
      const at = Module['_WebSoundMix'](some, s.context.sampleRate) >> 2;
      if (listen) {
        const block = HEAPF32.slice(at, at + some * 2);
        s.node.port.postMessage(block, [block.buffer]);
        s.sent += some;
      }
      frames -= some;
    }
    s.mixMs += performance.now() - from;
  }

  function heard({ data }) {
    if (data.gap) {
      const seconds = data.gap / s.context.sampleRate;
      s.gaps++;
      s.gapSeconds += seconds;
      if (seconds < 0.3) s.target = Math.min(MOST, s.target * 1.4), lowest = 0; // longer: something was loaded, no queue is meant for that
      return;
    }
    s.taken = data.taken;
    fill();
  }

  function fill() {
    const queued = s.sent - s.taken, need = Math.ceil(s.target * s.context.sampleRate) - queued;
    lowest = Math.min(lowest, queued);
    if (performance.now() - looked > 15000) { // never half empty: a shorter one will do, and is heard sooner
      if (looked && lowest > s.target * s.context.sampleRate / 2) s.target = Math.max(START, s.target * 0.85);
      lowest = Infinity;
      looked = performance.now();
    }
    if (s.open && need >= 128) mix(need, true);
  }

  // Before the page may be heard (no click or key yet) the sound goes on unheard: a movie waits for its end.
  function unheard() {
    if (s.context.state === 'running' && s.node) return void (clock = 0);
    if (navigator.userActivation?.hasBeenActive) s.context.resume();
    const now = performance.now();
    if (s.open && clock) mix(Math.min(9600, Math.round((now - clock) / 1000 * s.context.sampleRate)), false);
    clock = now;
  }

  s.start = () => { // -> 0: no sound to be had
    if (!s.context) {
      try {
        s.context = new AudioContext({ latencyHint: 'interactive' });
      } catch {
        return 0;
      }
      const url = URL.createObjectURL(new Blob([PLAYER], { type: 'text/javascript' }));
      s.context.audioWorklet.addModule(url).then(() => {
        s.node = new AudioWorkletNode(s.context, 'lr2-sound', { numberOfInputs: 0, outputChannelCount: [2] });
        s.node.port.onmessage = heard;
        s.node.connect(s.context.destination);
      }).catch((e) => err('no sound: ' + e)).finally(() => URL.revokeObjectURL(url));
      setInterval(unheard, 20);
    }
    s.open = true;
    clock = 0;
    return 1;
  };
  s.stop = () => {
    s.open = false;
    s.node?.port.postMessage(null);
  };
  return s;
})();
