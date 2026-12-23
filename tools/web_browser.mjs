// Drives the browser build in an installed Chrome or Edge, on Linux in the pinned Chrome (DevTools protocol, Node only, no
// packages): prints the page's console, presses keys, takes screenshots. `python tools/web.py serve` must be running.
//
//   node tools/web_browser.mjs [--edge] [--headed] [--query "nomovies&asyncify"] [--port 8420] STEP ...
//
// --inject FILE.js runs in the page before its own scripts (to watch what it asks of the browser).
// STEPs, in order:  wait:SECONDS   until:REGEX (a console line, 300 s at most)   shot:FILE.png   key:NAME[:SECONDS held]
//   reload[:QUERY] (waits for the saves to be written first; the same query unless one is given)   eval:JAVASCRIPT (its value is printed)
//   click:X:Y (parts of the canvas)
//   get:PAGE_PATH:FILE (a file of the page's file system, written here)   fps:SECONDS
// NAME: Enter Escape Space ArrowUp ArrowDown ArrowLeft ArrowRight or a letter. Ends the browser it started.
import { writeFileSync, readFileSync, mkdtempSync, rmSync } from 'node:fs';
import { spawn, execFileSync } from 'node:child_process';
import { tmpdir } from 'node:os';
import path from 'node:path';

const argv = process.argv.slice(2);
const flag = name => argv.includes(name) && !!argv.splice(argv.indexOf(name), 1);
const value = (name, other) => argv.includes(name) ? argv.splice(argv.indexOf(name), 2)[1] : other;
const edge = flag('--edge'), headed = flag('--headed');
const query = value('--query', ''), port = value('--port', '8420');
const inject = value('--inject', '');
// Linux: the Chrome that fetch_portable_toolchain.py --web put into the main checkout's toolchain/; LR2_BROWSER: another one.
const pinned = () => path.join(path.dirname(execFileSync('git', ['-C', import.meta.dirname, 'rev-parse',
  '--path-format=absolute', '--git-common-dir'], { encoding: 'utf8' }).trim()), 'toolchain/chrome/chrome');
const exe = process.env.LR2_BROWSER || (process.platform !== 'win32' ? pinned()
  : edge ? 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'
  : 'C:/Program Files/Google/Chrome/Application/chrome.exe');
const sleep = ms => new Promise(r => setTimeout(r, ms));
const profile = mkdtempSync(path.join(tmpdir(), 'lr2web-'));
// Linux: headless Chrome gives no WebGPU adapter by itself. With these it draws with its own software Vulkan (SwiftShader),
// the page's compositor too: otherwise there is no image for the canvas and the device is lost at the first frame.
const gpu = process.platform === 'linux' ? ['--enable-unsafe-webgpu', '--enable-features=Vulkan', '--use-angle=swiftshader',
  '--use-vulkan=swiftshader', '--enable-unsafe-swiftshader'] : [];
const proc = spawn(exe, [`--user-data-dir=${profile}`, '--remote-debugging-port=0', '--no-first-run',
  '--no-default-browser-check', '--window-size=900,800', ...(headed ? [] : ['--headless=new']), ...gpu, 'about:blank'],
  { stdio: 'ignore' });

const logs = [];
const log = s => { logs.push(s); console.log(s); };
const KEYS = { Enter: 13, Escape: 27, Space: 32, ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40 };

try {
  let page;
  for (let i = 0; !page; i++) {
    await sleep(500);
    // the browser picks a free port and writes it into its profile: two runs side by side never meet
    try {
      const debugPort = readFileSync(path.join(profile, 'DevToolsActivePort'), 'utf8').split('\n')[0];
      page = (await (await fetch(`http://127.0.0.1:${debugPort}/json`)).json()).find(t => t.type === 'page');
    }
    catch (e) { if (i > 40) throw e; }
  }
  const ws = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((ok, no) => { ws.onopen = ok; ws.onerror = no; });
  let id = 0;
  const waiting = new Map();
  const send = (method, params = {}) => new Promise(r => {
    waiting.set(++id, r);
    ws.send(JSON.stringify({ id, method, params }));
  });
  ws.onmessage = e => {
    const m = JSON.parse(e.data);
    if (waiting.has(m.id)) { waiting.get(m.id)(m); return waiting.delete(m.id); }
    if (m.method === 'Runtime.consoleAPICalled') log(m.params.args.map(a => a.value ?? a.description).join(' '));
    if (m.method === 'Runtime.exceptionThrown') {
      const d = m.params.exceptionDetails;
      log('Uncaught ' + (d.exception?.description || d.text));
    }
    if (m.method === 'Log.entryAdded') log(`[${m.params.entry.level}] ${m.params.entry.text} ${m.params.entry.url || ''}`);
    if (m.method === 'Inspector.targetCrashed') log('THE TAB CRASHED');
  };
  await send('Runtime.enable');
  await send('Log.enable');
  await send('Page.enable');
  await send('Page.addScriptToEvaluateOnNewDocument', { source: `window.lr2Frames = 0;
    const take = window.GPUCanvasContext?.prototype.getCurrentTexture;
    if (take) GPUCanvasContext.prototype.getCurrentTexture = function () { window.lr2Frames++; return take.call(this); };` });
  if (inject) await send('Page.addScriptToEvaluateOnNewDocument', { source: readFileSync(inject, 'utf8') });
  await send('Page.navigate', { url: `http://127.0.0.1:${port}/${query ? '?' + query : ''}` });

  for (const step of argv) {
    const [kind, ...rest] = step.split(':');
    if (kind === 'wait') await sleep(1000 * rest[0]);
    else if (kind === 'until') {
      const re = new RegExp(rest.join(':'));
      for (let i = 0; i < 600 && !logs.some(l => re.test(l)); i++) await sleep(500);
    } else if (kind === 'shot') {
      const r = await Promise.race([send('Page.captureScreenshot'), sleep(20000)]);
      if (r?.result?.data) writeFileSync(rest.join(':'), Buffer.from(r.result.data, 'base64'));
      else log('no screenshot: the page does not answer');
    } else if (kind === 'reload') { // reload[:QUERY]
      // the same tab and profile again: what the page kept (IndexedDB) is still there
      await sleep(6000); // the page writes its saves every 5 s
      logs.length = 0;
      const q = rest.length ? rest.join(':') : query;
      await send('Page.navigate', { url: `http://127.0.0.1:${port}/${q ? '?' + q : ''}` });
    } else if (kind === 'get') { // get:/path/in/the/page's/file/system:LOCAL_FILE
      const [from, ...to] = rest;
      const r = await send('Runtime.evaluate', { returnByValue: true, expression: `(() => { const b = Module.FS.readFile(${JSON.stringify(from)});
        let s = ''; for (let i = 0; i < b.length; i += 32768) s += String.fromCharCode(...b.subarray(i, i + 32768));
        return btoa(s); })()` });
      if (r.result?.result?.value !== undefined) writeFileSync(to.join(':'), Buffer.from(r.result.result.value, 'base64'));
      else log('cannot read ' + from);
    } else if (kind === 'fps') { // fps:SECONDS : frames shown, and the tab's main thread busy time for each
      await send('Performance.enable');
      const read = async () => ({
        ...Object.fromEntries((await send('Performance.getMetrics')).result.metrics.map(m => [m.name, m.value])),
        frames: (await send('Runtime.evaluate', { returnByValue: true, expression: 'window.lr2Frames' })).result.result.value });
      const from = await read();
      await sleep(1000 * rest[0]);
      const to = await read(), frames = to.frames - from.frames;
      log(`fps: ${(frames / (to.Timestamp - from.Timestamp)).toFixed(1)}, ` +
        `main thread ${(1000 * (to.TaskDuration - from.TaskDuration) / frames).toFixed(2)} ms a frame`);
    } else if (kind === 'eval') {
      const r = await send('Runtime.evaluate', { expression: rest.join(':'), awaitPromise: true, returnByValue: true });
      log('eval: ' + JSON.stringify(r.result?.result?.value ?? r.result?.exceptionDetails?.text));
    } else if (kind === 'key') {
      const [name, held = '0.15'] = rest;
      const letter = name.length === 1;
      const k = { key: letter ? name.toLowerCase() : name === 'Space' ? ' ' : name,
        code: letter ? 'Key' + name.toUpperCase() : name,
        windowsVirtualKeyCode: letter ? name.toUpperCase().charCodeAt(0) : KEYS[name] };
      await send('Input.dispatchKeyEvent', { type: 'keyDown', ...k, ...(k.key?.length === 1 && { text: k.key }) });
      await sleep(1000 * held);
      await send('Input.dispatchKeyEvent', { type: 'keyUp', ...k });
    } else if (kind === 'click') { // click:X:Y, parts of the canvas
      const box = JSON.parse((await send('Runtime.evaluate', { returnByValue: true, expression:
        "JSON.stringify(document.querySelector('canvas').getBoundingClientRect())" })).result.result.value);
      const at = { x: box.x + box.width * rest[0], y: box.y + box.height * rest[1], button: 'left', clickCount: 1 };
      await send('Input.dispatchMouseEvent', { ...at, type: 'mouseMoved', button: 'none' });
      await sleep(500);
      await send('Input.dispatchMouseEvent', { ...at, type: 'mousePressed' });
      await sleep(150);
      await send('Input.dispatchMouseEvent', { ...at, type: 'mouseReleased' });
    } else log('unknown step ' + step);
  }
  await Promise.race([send('Browser.close'), sleep(3000)]);
} finally {
  await sleep(500);
  proc.kill();
  try { rmSync(profile, { recursive: true, force: true }); } catch {}
}
process.exit(0);
