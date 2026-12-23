// Numbers of how the game runs, for a page that was opened with ?perf (WEB.md "Measuring"): a box in the corner, a line in the console
// every five seconds, and all of it as text from lr2Perf.report(). Without ?perf only the counters' few additions are left.
Module['lr2Perf'] = (() => {
  const p = { start() {}, end() {}, shown() {}, card() {} };
  if (typeof location === 'undefined' || !new URLSearchParams(location.search).has('perf')) return p;

  const WINDOW = 5000; // ms
  const began = performance.now();
  let frames = []; // { at: when the picture was handed over, gap: since the one before, work: ms of the page's thread, input: ms since the key }
  let waited = 0, cardWaits = 0; // of the frame: ms that the page was free; of all: refreshes left out for the card
  let last = 0, resumed = 0, key = 0, sampled = 0, refresh = 0;
  let mixed = 0, mixPerSecond = 0, mixAt = began;
  let slow = 0, worst = 0, pictures = 0; // since the start
  let gpu = '';
  const stalls = []; // { at, ms } of the page's thread
  addEventListener('keydown', (e) => { if (!e.repeat && !key) key = e.timeStamp; }, true);
  try {
    new PerformanceObserver((list) => {
      for (const e of list.getEntries()) stalls.push({ at: Math.round((e.startTime - began) / 100) / 10, ms: Math.round(e.duration) });
      if (stalls.length > 40) stalls.splice(0, stalls.length - 40);
    }).observe({ type: 'longtask' });
  } catch {
    // not in this browser
  }
  navigator.gpu?.requestAdapter().then((a) => {
    gpu = [a?.info?.vendor, a?.info?.architecture, a?.info?.description].filter(Boolean).join(' ') || 'not told';
  });
  // The screen's rate: the shortest usual distance of its refreshes.
  const ticks = [];
  requestAnimationFrame(function tick(t) {
    ticks.push(t);
    if (ticks.length > 60) ticks.shift();
    const d = ticks.slice(1).map((x, i) => x - ticks[i]).sort((a, b) => a - b);
    refresh = d[d.length >> 2] || 0;
    requestAnimationFrame(tick);
  });

  // The program's sleeps (a movie's next picture, the graphics card's answer) are no work.
  const timer = globalThis.setTimeout;
  globalThis.setTimeout = (f, ms, ...rest) => {
    const from = performance.now();
    return timer((...a) => { if (resumed && from >= resumed) waited += performance.now() - from; f(...a); }, ms, ...rest);
  };
  p.card = (ms) => { cardWaits++; waited += ms; };
  p.start = () => { // the browser gave the thread back for a frame: the keys are read after this
    resumed = performance.now();
    waited = 0;
    if (key) { sampled = key; key = 0; }
  };
  p.shown = () => { // the frame's commands are with the graphics card
    const now = performance.now();
    pictures++;
    if (last) {
      const gap = now - last;
      if (gap > 50) slow++;
      worst = Math.max(worst, gap);
      frames.push({ at: now, gap, work: 0, input: sampled ? now - sampled : 0 });
    }
    sampled = 0;
    last = now;
    while (frames.length && frames[0].at < now - WINDOW) frames.shift();
  };
  p.end = () => { // resumed is 0 while refreshes are left out (Plus' frame limit)
    if (frames.length && resumed) frames[frames.length - 1].work = Math.max(0, performance.now() - resumed - waited);
    resumed = 0;
  };

  const at = (list, part) => (list.length ? list.slice().sort((a, b) => a - b)[Math.min(list.length - 1, Math.floor(list.length * part))] : 0);
  const n = (x, digits = 1) => x.toFixed(digits);
  function lines() {
    const s = Module['lr2Sound'], gaps = frames.map((f) => f.gap), work = frames.map((f) => f.work);
    const keys = frames.map((f) => f.input).filter(Boolean), span = gaps.reduce((a, b) => a + b, 0);
    const c = Module['canvas'], ctx = s.context;
    return [
      `pictures ${n(span ? 1000 * frames.length / span : 0)} a second, screen ${n(refresh ? 1000 / refresh : 0, 0)} Hz`,
      `between two: middle ${n(at(gaps, 0.5))}, 1 of 100 over ${n(at(gaps, 0.99))}, longest ${n(at(gaps, 1))} ms`,
      `page's work a picture: middle ${n(at(work, 0.5))}, longest ${n(at(work, 1))} ms`,
      `sound: ${s.gaps} gaps, ${n(s.gapSeconds * 1000, 0)} ms in all; queue ${n((s.sent - s.taken) / (ctx?.sampleRate || 1) * 1000, 0)} of ${n(s.target * 1000, 0)} ms`,
      `sound: ${ctx ? `${ctx.state}, ${ctx.sampleRate} Hz, output ${n((ctx.baseLatency + (ctx.outputLatency || 0)) * 1000, 0)} ms` : 'none'}, mixing ${n(mixPerSecond)} ms a second`,
      `key to picture: ${keys.length ? n(keys[keys.length - 1]) + ' ms' : 'press one'}`,
      `since the start: ${n((performance.now() - began) / 1000, 0)} s, ${pictures} pictures, ${slow} later than 50 ms, longest ${n(worst, 0)} ms`,
      `${c.width} x ${c.height}, card: ${gpu}, waited for it ${cardWaits} times`,
    ];
  }
  p.report = () => [...lines(), 'page held up (second: ms): ' + (stalls.map((x) => `${x.at}: ${x.ms}`).join(', ') || 'never over 50 ms'), navigator.userAgent].join('\n');
  globalThis.lr2Perf = p;

  const box = document.createElement('pre');
  box.style.cssText = 'position:fixed;left:0;top:0;margin:0;padding:6px 8px;z-index:1000;font:12px/1.35 monospace;color:#fff;background:#000b;pointer-events:none;white-space:pre';
  document.documentElement.appendChild(box);
  let turns = 0;
  setInterval(() => {
    const s = Module['lr2Sound'], now = performance.now();
    mixPerSecond = (s.mixMs - mixed) / ((now - mixAt) / 1000);
    mixed = s.mixMs;
    mixAt = now;
    box.textContent = lines().join('\n');
    if (++turns % 5 === 0) console.log('perf: ' + lines().join(' | '));
  }, 1000);
  return p;
})();
