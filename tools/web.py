#!/usr/bin/env python3
"""The browser build (WEB.md): the game as WebAssembly in build-web/, and a local server to play it.

  python tools/web.py build [ninja args]   SDL3 (once), then lr2.js/.wasm (Asyncify), lr2-jspi.js/.wasm and index.html
  python tools/web.py serve [--port N]     http://127.0.0.1:8420/ with the installed game's files under /game/ (read only,
                                           this machine only). The game folder is that of toolchain/local.json's "game".

The toolchain: python -I tools/fetch_portable_toolchain.py --web
"""
import argparse
import hashlib
import http.server
import json
import os
import shutil
import subprocess
import sys
import urllib.parse
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fetch_portable_toolchain as tc
import netplay_build
import port

TOOLS = tc.DEST
BUILD = ROOT / "build-web"
EMSDK = (TOOLS / "emscripten").resolve()  # one name for it, or two checkouts that share it clear each other's cache
if sys.platform == "win32":
    CMAKE, NINJA = TOOLS / "cmake/bin/cmake.exe", TOOLS / "ninja/ninja.exe"
    NODE = TOOLS / "node/node.exe"
    EMCMAKE = [EMSDK / "emscripten/emcmake.exe"]
    NEEDS = ["cmake", "ninja"]
else:  # cmake and ninja are the system's
    CMAKE, NINJA = shutil.which("cmake") or "cmake", shutil.which("ninja") or "ninja"
    NODE = TOOLS / "node/bin/node"
    EMCMAKE = [sys.executable, EMSDK / "emscripten/emcmake.py"]
    NEEDS = []
JOBS = os.environ.get("LR2_JOBS") or "4"  # each compile takes memory


def environment():
    """Emscripten's configuration, ours only: nothing of an installed emsdk is read or changed."""
    BUILD.mkdir(exist_ok=True)
    cfg = BUILD / "emscripten.cfg"
    cfg.write_text("".join(f"{k} = {v!r}\n" for k, v in (
        ("LLVM_ROOT", (EMSDK / "bin").as_posix()), ("BINARYEN_ROOT", EMSDK.as_posix()),
        ("NODE_JS", NODE.as_posix()))))
    return dict(os.environ, EM_CONFIG=str(cfg), EMSDK_PYTHON=sys.executable)


def run(args, env):
    p = subprocess.run([str(a) for a in args], env=env)
    if p.returncode:
        port.die(f"failed: {Path(str(args[0])).name} (exit {p.returncode})")


def configure(src, out, env, *defs):
    run([*EMCMAKE, CMAKE, "-S", src, "-B", out, "-G", "Ninja",
         f"-DCMAKE_MAKE_PROGRAM={Path(NINJA).as_posix()}", *defs], env)


# Faults of the pinned SDL in the browser, fixed in a copy of its source (WEB.md): file -> (old, new)
SDL_FIXES = {
    "src/gpu/webgpu/SDL_gpu_webgpu.c": [
        # the depth test was off unless depth writes were on too: the sea was drawn over the cars
        ("enable_depth_test && pipeline->createInfo.depth_stencil_state.enable_depth_write ? SDLToWebGPU_CompareFunc",
         "enable_depth_test ? SDLToWebGPU_CompareFunc"),
        (".depthWriteEnabled = pipeline->createInfo.depth_stencil_state.enable_depth_write,",
         ".depthWriteEnabled = pipeline->createInfo.depth_stencil_state.enable_depth_test && pipeline->createInfo.depth_stencil_state.enable_depth_write,"),
        # the bias is signed
        (".depthBias = (Uint32)", ".depthBias = (Sint32)"),
        # with the most frames under way it asked again after a timer (4 ms and more, away from the screen's refresh): at the next refresh
        ("""    while (*swapchain_texture == NULL) {
        WEBGPU_INTERNAL_Spin();
""", """    while (*swapchain_texture == NULL) {
        WebNextRefresh();
"""),
        ("static bool WEBGPU_WaitAndAcquireSwapchainTexture(", """EM_ASYNC_JS(void, WebNextRefresh, (void), {
    const from = performance.now();
    await new Promise(resolve => requestAnimationFrame(resolve));
    Module["lr2Perf"].card(performance.now() - from);
});

static bool WEBGPU_WaitAndAcquireSwapchainTexture("""),
        # one write for each uniform buffer, not one for each of the frame's few hundred settings
        ("""    for (int i = 0; i < cmdBuf->numQueuedUniformUploads; i++) {
        WebGPUQueuedUniformDataUpload upload = cmdBuf->queuedUniformUploads[i];

        wgpuQueueWriteBuffer(cmdBuf->queue, cmdBuf->renderer->uniformBuffers[upload.slot]->activeBuffer->buffer, upload.offset, upload.data, upload.length);
        SDL_free(upload.data);
    }
""", """    static Uint8 *whole = NULL;
    if (!whole) {
        whole = SDL_malloc(DEFAULT_UNIFORM_BUFFER_SIZE);
    }
    for (Uint32 slot = 0; slot < MAX_UNIFORM_BUFFERS_PER_STAGE * 3; slot++) {
        Uint32 from = DEFAULT_UNIFORM_BUFFER_SIZE, to = 0;
        for (int i = 0; i < cmdBuf->numQueuedUniformUploads; i++) {
            const WebGPUQueuedUniformDataUpload *upload = &cmdBuf->queuedUniformUploads[i];
            if (upload->slot == slot) {
                SDL_memcpy(whole + upload->offset, upload->data, upload->length);
                from = SDL_min(from, upload->offset);
                to = SDL_max(to, upload->offset + upload->length);
            }
        }
        if (to > from) {
            wgpuQueueWriteBuffer(cmdBuf->queue, cmdBuf->renderer->uniformBuffers[slot]->activeBuffer->buffer, from, whole + from, (to - from + 3) & ~3u);
        }
    }
    for (int i = 0; i < cmdBuf->numQueuedUniformUploads; i++) {
        SDL_free(cmdBuf->queuedUniformUploads[i].data);
    }
"""),
    ],
    "src/video/emscripten/SDL_emscriptenvideo.c": [
        # a new window that is not full screen ended the page's own full screen
        ("if ((fullscreen == SDL_FULLSCREEN_OP_ENTER) == fsevent.isFullscreen) {",
         "if ((fullscreen == SDL_FULLSCREEN_OP_ENTER) == fsevent.isFullscreen || (!fullscreen && !(window->flags & SDL_WINDOW_FULLSCREEN))) {"),
    ],
    "src/video/emscripten/SDL_emscriptenevents.c": [
        # F11 is the browser's: its full screen
        ("    return prevent_default;\n}\n\nstatic EM_BOOL Emscripten_HandleKeyPress(",
         "    return prevent_default && scancode != SDL_SCANCODE_F11;\n}\n\nstatic EM_BOOL Emscripten_HandleKeyPress("),
    ],
    "src/audio/emscripten/SDL_emscriptenaudio.c": [
        # an event still waiting when the device was closed ran on the freed device once another was open
        ("SDL3.audio_playback.scriptProcessorNode.disconnect();",
         "SDL3.audio_playback.scriptProcessorNode['onaudioprocess'] = null; SDL3.audio_playback.scriptProcessorNode.disconnect();"),
    ],
}


def sdl(env):
    """The static SDL3 for the browser, with its WebGPU backend, built once. -> its install directory"""
    defs = ["-DCMAKE_BUILD_TYPE=Release", "-DSDL_STATIC=ON", "-DSDL_SHARED=OFF", "-DSDL_INSTALL=ON",
            "-DSDL_TEST_LIBRARY=OFF", "-DSDL_TESTS=OFF", "-DSDL_EXAMPLES=OFF", f"-DSDL_REVISION={tc.SDL_COMMIT}"]
    key = hashlib.sha1(" ".join([tc.TOOLS[tc.SDL][1], tc.WEB_TOOLS["emscripten"][1], *defs, repr(SDL_FIXES)]).encode()).hexdigest()[:10]
    out = TOOLS / f"sdl3-web-{key}"
    if out.exists():
        return out
    print("building SDL3 for the browser (once) ...", flush=True)
    tmp = TOOLS / f".sdl3-web-{key}-{os.getpid()}"
    shutil.copytree(TOOLS / tc.SDL, tmp / "src")
    for name, fixes in SDL_FIXES.items():
        source = tmp / "src" / name
        text = source.read_bytes()
        for old, new in fixes:
            if text.count(old.encode()) != 1:
                port.die(f"SDL fix does not apply: {old}")
            text = text.replace(old.encode(), new.encode())
        source.write_bytes(text)
    configure(tmp / "src", tmp / "build", env, *defs, f"-DCMAKE_INSTALL_PREFIX={(tmp / 'out').as_posix()}")
    run([NINJA, "-C", tmp / "build", f"-j{JOBS}", "install"], env)
    try:
        (tmp / "out").rename(out)  # whole or not at all
    except OSError:
        if not out.exists():
            raise
    shutil.rmtree(tmp, ignore_errors=True)
    return out


def build(args):
    missing = [n for n in [tc.SDL, *NEEDS, *tc.WEB_TOOLS] if not tc.installed(n)]
    if missing:
        port.die(f"toolchain incomplete ({', '.join(missing)}): python -I tools/fetch_portable_toolchain.py --web")
    env = environment()
    lib = sdl(env)
    cache = BUILD / "CMakeCache.txt"
    if not (BUILD / "build.ninja").exists() or lib.as_posix() not in cache.read_text(errors="replace"):
        cache.unlink(missing_ok=True)
        configure(ROOT / "port/web", BUILD, env, f"-DSDL3_LIB={lib.as_posix()}")
    jobs = [] if any(a.startswith("-j") for a in args) else [f"-j{JOBS}"]
    netplay_build.write_header(BUILD)
    run([NINJA, "-C", BUILD, *jobs, *args], env)
    for name in ("lr2", "lr2-jspi"):  # two programs, two maps
        wrong = netplay_build.write_ranges(BUILD, BUILD / f"{name}.map", f"{name}.ranges.txt")
        if wrong:
            port.die(wrong)


# --- serve

PROGRAM = {"": "index.html", "index.html": "index.html", "lr2.js": "lr2.js", "lr2.wasm": "lr2.wasm",
           "lr2-jspi.js": "lr2-jspi.js", "lr2-jspi.wasm": "lr2-jspi.wasm",
           "lr2.ranges.txt": "lr2.ranges.txt", "lr2-jspi.ranges.txt": "lr2-jspi.ranges.txt"}
TYPES = {".txt": "text/plain", ".html": "text/html; charset=utf-8", ".js": "text/javascript", ".wasm": "application/wasm",
         ".json": "application/json"}


def game_files(game):
    """-> {path below the game folder: file}, without the programs"""
    return {p.relative_to(game).as_posix(): p for p in sorted(game.rglob("*"))
            if p.is_file() and p.suffix.lower() not in (".exe", ".dll")}


def serve(number):
    game = Path(port.config()["game"]).parent
    files = game_files(game)
    if not any(n.lower() == "gamedata.gtc" for n in files):
        port.die(f"no GAMEDATA.GTC in {game} (python tools/port.py setup --game <the installed exe>)")
    index = json.dumps([{"path": n, "size": p.stat().st_size} for n, p in files.items()]).encode()
    hosts = {f"127.0.0.1:{number}", f"localhost:{number}"}

    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_GET(self):
            # A page of another site must not read the game through a name that points here.
            if self.headers.get("Host") not in hosts:
                return self.send_error(403)
            path = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path).lstrip("/")
            body, source, kind = None, None, "application/octet-stream"
            if path == "game/index.json":
                body, kind = index, TYPES[".json"]
            elif path.startswith("game/"):
                source = files.get(path[5:])  # only what is listed: no other path can be asked for
            elif path in PROGRAM:
                source = BUILD / PROGRAM[path]
                kind = TYPES[source.suffix]
            if body is None:
                if source is None or not source.is_file():
                    return self.send_error(404)
            self.send_response(200)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body) if body is not None else source.stat().st_size))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            if body is not None:
                self.wfile.write(body)
            else:
                with open(source, "rb") as f:
                    shutil.copyfileobj(f, self.wfile, 1 << 20)

    with http.server.ThreadingHTTPServer(("127.0.0.1", number), Handler) as server:
        print(f"http://127.0.0.1:{number}/   (game: {game}; Ctrl+C ends)", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "build":
        return build(sys.argv[2:])
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("command", choices=["build", "serve"])
    p.add_argument("--port", type=int, default=8420)
    a = p.parse_args()
    serve(a.port)


if __name__ == "__main__":
    sys.exit(main())
