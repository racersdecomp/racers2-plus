# Spike: SDL GPU on Vulkan, D3D12 and in browsers (GRAPHICS.md step 3)

Run 2026-12-21, throwaway code outside the repo (`C:/Users/dcole/src/rp-spike-son442`, may be deleted). The project's
SDL pin was not changed.

## Result

The chain works. One HLSL file gives SPIR-V, DXIL, MSL and WGSL; a textured, alpha-blended triangle with a uniform in
each stage draws on Vulkan, D3D12 and WebGPU. No hand-written WGSL is needed.

**SDL commit that works (the proposed pin): `5bd067cf1f16f27db721d142d2fbb6fbcde85c78`** (`main`, 2026-12-21, reports
3.5.3), built from source, no patches.

| run | driver | result |
|---|---|---|
| native, Windows 11 | vulkan | pass |
| native, Windows 11 | direct3d12 | pass; readback identical to Vulkan in all 640×480 pixels |
| Chrome 159.0.8154.110, headless | webgpu, Asyncify and JSPI | pass |
| Edge 159.0.4402.72, headless | webgpu, Asyncify | pass |
| Firefox 162.0.1, window | webgpu, Asyncify and JSPI | pass |
| Firefox 162.0.1, headless | webgpu | no adapter (`requestAdapter` returned null) |

"Pass" = seven pixels read back from the offscreen target have the same values as native. They cover the clear colour,
the texture, the BGRA vertex swizzle, the blend, both uniforms and a row-vector matrix with a translation. Chrome's
canvas screenshot also shows the same picture as the native readback. All three report BC2, D24S8 and D32FS8 as
supported (this machine: RTX 4080 Laptop and Intel Arc; which adapter SDL picked was not logged).

## Shader chain

Tools, all prebuilt:

| step | tool | from | SHA-256 of the download |
|---|---|---|---|
| HLSL → DXIL, SPIR-V | DXC 1.10.2611 (`dxc_2026_11_26.zip`) | microsoft/DirectXShaderCompiler release `v1.10.2611` | `c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113` |
| SPIR-V → WGSL | Tint (`bin/tint.exe` in the Windows Release tarball) | google/dawn release `v20261218.113410` | `9207c1c0796154f4167b458e0a94b90b68648f9e2cac5f2845f0098335e656ab` |
| SPIR-V → MSL | `shadercross.exe` 3.0.0 (SPIRV-Cross inside) | libsdl-org/SDL_shadercross CI artifact 17246896311 (`SDL3_shadercross-mingw64`, commit `8b02e477`) | `182a485af5ff5cf36b770783a672a4ecb91f7a405f02401282493130cb665933` |

```
dxc -T vs_6_0 -E main -D VERTEX quad.hlsl -Fo quad.vert.dxil
dxc -T vs_6_0 -E main -D VERTEX -D SPIRV -spirv -fspv-target-env=vulkan1.0 quad.hlsl -Fo quad.vert.spv
shadercross quad.vert.spv -s SPIRV -d MSL -t vertex -e main -o quad.vert.msl
tint --format wgsl quad.vert.spv -o quad.vert.wgsl
# fragment: -T ps_6_0, no -D VERTEX, -t fragment
```

```hlsl
#ifdef VERTEX
cbuffer PerDraw : register(b0, space1) { row_major float4x4 world; };
struct VSIn { float3 pos : TEXCOORD0; float2 uv : TEXCOORD1; float4 bgra : TEXCOORD2; };
struct VSOut { float4 col : TEXCOORD0; float2 uv : TEXCOORD1; float4 pos : SV_Position; };
VSOut main(VSIn i) {
    VSOut o;
    o.pos = mul(float4(i.pos, 1), world);   // row vector x matrix, as D3D8
    o.uv = i.uv;
    o.col = i.bgra.bgra;                    // D3DCOLOR is B,G,R,A in memory
    return o;
}
#else
#if defined(SPIRV)
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] Texture2D tex : register(t0, space2);
[[vk::combinedImageSampler]][[vk::binding(0, 2)]] SamplerState smp : register(s0, space2);
#else
Texture2D tex : register(t0, space2);
SamplerState smp : register(s0, space2);
#endif
cbuffer Stage : register(b0, space3) { float4 factor; };
struct VSOut { float4 col : TEXCOORD0; float2 uv : TEXCOORD1; };
float4 main(VSOut i) : SV_Target0 {
    float4 c = tex.Sample(smp, i.uv) * i.col * factor;
    if (c.a <= 127.0 / 255.0 * 0.25) discard;
    return c;
}
#endif
```

What we learned:

- **One SPIR-V blob serves Vulkan and WGSL.** Tint splits a combined image sampler at binding *n* into texture 2*n* and
  sampler 2*n*+1, which is the order SDL's WebGPU backend builds (`SDL_gpu_webgpu.c`). Groups 0-3 carry over. Checked
  in the output with two textures (2D + cube: bindings 0, 1, 2, 3); only one texture was run on a GPU.
- **MSL bindings** come out as `buffer(0)` for the uniform and `texture(n)`/`sampler(n)`, SDL's Metal order. The entry
  point is renamed `main0`: the app must pass that name for MSL.
- The prebuilt Tint has **no MSL writer** (`--format` lists none; a `.metal` output name silently gives SPIR-V text).
- `row_major` + `mul(v, M)` with D3D-layout matrices is correct on all three drivers.
- The shadercross artifact **expires 2027-03-18**. Before the project depends on it, keep a copy or build
  shadercross from source (it needs SPIRV-Cross from KhronosGroup, a source this spike did not use).
- Naga was not used (no prebuilt binary; no Rust toolchain here).

## Web build

Emscripten 7.0.5 (emsdk `releases-0c579737e35d4ae5609d3984dbda51ac113f7dff`), unpacked in a local directory,
`emsdk activate` without `--permanent`. SDL turns `SDL_WEBGPU` on by itself and links `--use-port=emdawnwebgpu`, which
downloads `emdawnwebgpu_pkg-v20261105.214757.zip` from google/dawn on the first build: a second pin that comes with the
Emscripten version.

```
emcmake cmake -S app -B build -G Ninja -DCMAKE_BUILD_TYPE=Release     # app: add_subdirectory(<SDL>), SDL_STATIC
link options: -sASYNCIFY (or -sJSPI), -sALLOW_MEMORY_GROWTH
```

Native: the project's llvm-mingw 20261215, CMake 4.4.6 and Ninja, same `add_subdirectory`. A source zip has no git
data, so set `SDL_REVISION` when pinning (the spike logged `HEAD-HASH-NOTFOUND`).

## Asyncify and the blocking main loop

A plain `while (running) { events; draw; SDL_Delay(16); }` runs unchanged with either flag. Without one, SDL refuses
to create the WebGPU device (an assertion in debug mode).

| spike.wasm | raw | gzip -9 | brotli |
|---|---|---|---|
| no suspend support (cannot run) | 882,287 | 283,128 | 218,701 |
| `-sASYNCIFY` | 1,227,227 (+39%) | 370,383 (+31%) | 276,408 (+26%) |
| `-sJSPI` | 891,974 (+1%) | 285,040 (+1%) | 220,460 (+1%) |

`spike.js` differs by at most 10 KB raw. These are SDL plus a tiny program. Asyncify rewrites code that can be on the
stack during a wait, so the game's figure will differ; it was not measured, and neither was the speed cost.

**JSPI is the better choice if its browser coverage is enough**: SDL's `emscripten_has_asyncify()` check accepts it,
and it passed in Chrome and Firefox (not run in Edge).

**The loop is not paced by the display.** With no `SDL_Delay`, Chrome ran 120 frames in 0.43 s (about 280 fps), with
either flag, although the swapchain uses SDL's default vsync mode. The game must pace its own frames on the web.
(With `SDL_Delay(16)`: 2.2 to 3.0 s for 120 frames in browsers, 2.1 s native.)

## Not verified

- **MSL**: generated and read, never compiled or run (no Mac). No `.metallib`.
- Linux, macOS, Steam Deck, Safari, mobile browsers, a second GPU vendor.
- `discard` compiles everywhere but no pixel of the test takes it.
- Only one texture, one uniform per stage, one pipeline; no depth/stencil target, depth bias, line fill, cube map,
  BC2 upload, mips, resize, fullscreen, input events in the browser, long runs, or a JSPI wait reached from a
  JavaScript callback.
- Native debug mode was on, but whether the Vulkan and D3D12 validation layers were installed and active was not
  checked. The browsers logged no WebGPU validation errors.
- From the source, not run: the WebGPU backend still casts the constant depth bias to `Uint32`
  (`SDL_gpu_webgpu.c:3564`). A negative bias (towards the viewer, which D3D8 `ZBIAS` needs) would likely break; patch
  or emulate when step 7 gets there.
