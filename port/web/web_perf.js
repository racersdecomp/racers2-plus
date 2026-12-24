// Numbers of how the game runs, for a page that was opened with ?perf (WEB.md "Measuring"): a box in the corner, a line in the console
// every five seconds, and all of it as text from lr2Perf.report(). Without ?perf only the counters' few additions are left.
Module['lr2Perf'] = (() => {
  const p = { start() {}, end() {}, shown() {}, card() {} };
  if (typeof location === 'undefined' || !new URLSearchParams(location.search).has('perf')) return p;

  const WINDOW = 5000; // ms
  const began = performance.now();
  // { at: when the picture was handed over, gap: since the one before, work: ms of the page's thread, input: ms since the key,
  //   screen, card, timer: ms of the gap spent waiting for the refresh, for the card, in a timer; made: pipelines }
  let frames = [];
  let waited = 0, cardWaits = 0; // of the frame: ms that the page was free; of all: refreshes left out for the card
  let last = 0, resumed = 0, key = 0, sampled = 0, refresh = 0;
  let mixed = 0, mixPerSecond = 0, mixAt = began;
  let slow = 0, worst = 0, pictures = 0; // since the start
  let gpu = '';
  const stalls = []; // { at, ms } of the page's thread
  let screenMs = 0, cardMs = 0, timerMs = 0, made = 0, slept = 0; // since the last picture
  let answers = []; // { at, ms }: from a frame's hand-over until the browser says that the card has drawn it
  const pipelines = { first: 0, firstMs: 0, later: 0, laterMs: 0 }; // before the first picture and after; longest ms until the browser had made them
  const late = [], causes = {}; // pictures later than 50 ms: the last ones; how many of each cause
  let earlier = 0; // pipelines of the picture before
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
    return timer((...a) => {
      const ms = performance.now() - from;
      if (resumed && from >= resumed) { waited += ms; timerMs += ms; }
      f(...a);
    }, ms, ...rest);
  };
  // What only the page can see of the card.
  const queue = globalThis.GPUQueue?.prototype, device = globalThis.GPUDevice?.prototype;
  if (queue && device) {
    const done = queue.onSubmittedWorkDone, make = device.createRenderPipeline;
    queue.onSubmittedWorkDone = function () {
      const from = performance.now(), answer = done.call(this);
      answer.then(() => { answers.push({ at: performance.now(), ms: performance.now() - from }); }, () => {});
      return answer;
    };
    device.createRenderPipeline = function (what) {
      const from = performance.now(), when = pictures ? 'later' : 'first';
      this.pushErrorScope('validation'); // its answer comes when the pipeline was taken
      const pipeline = make.call(this, what);
      this.popErrorScope().then((error) => {
        pipelines[when + 'Ms'] = Math.max(pipelines[when + 'Ms'], performance.now() - from);
        if (error) console.error('pipeline: ' + error.message);
      }, () => {});
      pipelines[when]++;
      made++;
      return pipeline;
    };
  }
  p.card = (ms) => { cardWaits++; waited += ms; cardMs += ms; };
  p.start = () => { // the browser gave the thread back for a frame: the keys are read after this
    resumed = performance.now();
    if (slept) screenMs += resumed - slept;
    slept = 0;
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
      const frame = { at: now, gap, work: 0, input: sampled ? now - sampled : 0, screen: screenMs, card: cardMs, timer: timerMs, made };
      frames.push(frame);
      if (gap > 50) {
        // The card is behind for a picture or two after pipelines were made.
        const parts = { 'the page': gap - screenMs - cardMs - timerMs, 'the refresh': screenMs, 'the card': cardMs, 'a timer': timerMs };
        const most = Object.keys(parts).reduce((a, b) => (parts[b] > parts[a] ? b : a));
        const cause = (made || earlier) && most !== 'the page' ? 'new pipelines' : most;
        causes[cause] = (causes[cause] || 0) + 1;
        late.push(`${((now - began) / 1000).toFixed(1)}: ${gap.toFixed(0)} = page ${parts['the page'].toFixed(0)} + refresh ${screenMs.toFixed(0)} + card ${cardMs.toFixed(0)} + timer ${timerMs.toFixed(0)}, ${made} pipelines`);
        if (late.length > 25) late.shift();
      }
    }
    earlier = made;
    screenMs = cardMs = timerMs = made = 0;
    sampled = 0;
    last = now;
    while (frames.length && frames[0].at < now - WINDOW) frames.shift();
    while (answers.length && answers[0].at < now - WINDOW) answers.shift();
  };
  p.end = () => { // resumed is 0 while refreshes are left out (Plus' frame limit)
    if (frames.length && resumed) frames[frames.length - 1].work = Math.max(0, performance.now() - resumed - waited);
    resumed = 0;
    slept = performance.now();
  };

  const at = (list, part) => (list.length ? list.slice().sort((a, b) => a - b)[Math.min(list.length - 1, Math.floor(list.length * part))] : 0);
  const n = (x, digits = 1) => x.toFixed(digits);
  function lines() {
    const s = Module['lr2Sound'], gaps = frames.map((f) => f.gap), work = frames.map((f) => f.work);
    const keys = frames.map((f) => f.input).filter(Boolean), span = gaps.reduce((a, b) => a + b, 0);
    const done = answers.map((a) => a.ms), waits = (part) => `${n(at(frames.map((f) => f[part]), 0.5))}, longest ${n(at(frames.map((f) => f[part]), 1))}`;
    const c = Module['canvas'], ctx = s.context;
    return [
      `pictures ${n(span ? 1000 * frames.length / span : 0)} a second, screen ${n(refresh ? 1000 / refresh : 0, 0)} Hz`,
      `between two: middle ${n(at(gaps, 0.5))}, 1 of 100 over ${n(at(gaps, 0.99))}, longest ${n(at(gaps, 1))} ms`,
      `page's work a picture: middle ${n(at(work, 0.5))}, longest ${n(at(work, 1))} ms`,
      `waits a picture: refresh ${waits('screen')}; card ${waits('card')}; timer ${waits('timer')} ms`,
      `card's answer after: middle ${n(at(done, 0.5))}, 1 of 10 over ${n(at(done, 0.9))}, longest ${n(at(done, 1))} ms`,
      `pipelines: ${pipelines.first} before the first picture, ready after ${n(pipelines.firstMs, 0)} ms; ${pipelines.later} later, longest ${n(pipelines.laterMs, 0)} ms`,
      `sound: ${s.gaps} gaps, ${n(s.gapSeconds * 1000, 0)} ms in all; queue ${n((s.sent - s.taken) / (ctx?.sampleRate || 1) * 1000, 0)} of ${n(s.target * 1000, 0)} ms`,
      `sound: ${ctx ? `${ctx.state}, ${ctx.sampleRate} Hz, output ${n((ctx.baseLatency + (ctx.outputLatency || 0)) * 1000, 0)} ms` : 'none'}, mixing ${n(mixPerSecond)} ms a second`,
      `key to picture: ${keys.length ? n(keys[keys.length - 1]) + ' ms' : 'press one'}`,
      `since the start: ${n((performance.now() - began) / 1000, 0)} s, ${pictures} pictures, ${slow} later than 50 ms, longest ${n(worst, 0)} ms`,
      `later than 50 ms because of: ${Object.entries(causes).map(([k, v]) => `${k} ${v}`).join(', ') || 'none'}`,
      `${c.width} x ${c.height}, card: ${gpu}, waited for it ${cardWaits} times`,
    ];
  }
  p.report = () => [...lines(), 'the last ones (second: ms = parts):', ...late.map((x) => '  ' + x), 'page held up (second: ms): ' + (stalls.map((x) => `${x.at}: ${x.ms}`).join(', ') || 'never over 50 ms'), navigator.userAgent].join('\n');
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
