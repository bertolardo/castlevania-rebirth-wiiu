# GX renderer extraction map

This document records the renderer extraction boundaries. The native GX2 backend now exists in `src/runtime/gx_render_wiiu.cpp`; it is experimental and still lacks complete EFB copy format support, DRC mirroring and hardware validation.

## Current source shape

`src/runtime/gx_render.cpp` is 1,106 lines and contains approximately 199 OpenGL calls. It currently owns all of the following:

| Area | Current functions / source region | Porting treatment |
|---|---|---|
| GX vertex decoding and CPU transform | `read_comp`, `read_color`, `setup_vertex_pipeline`, `decode_vertex`, `light_channel`, `transform` (roughly lines 203-486) | Keep as renderer-independent CPU code initially. It consumes CP/XF state and emits the internal `Vtx` format. |
| GX state tracking | `gx_cp_written`, `gx_xf_write`, `gx_xf_indexed`, `gx_bp_hook` | Keep the public hooks stable while moving their graphics side effects behind a backend interface. |
| Shader compilation / TEV | `compile`, `get_prog` (lines 54-100) | OpenGL-specific. TEV register interpretation can be shared, but generated GLSL cannot be used as GX2 shader bytecode. |
| EFB allocation and resolve | `create_efb`, `efb_read_fbo`, `resize_efb` | Replace with GX2 color/depth buffers and explicit resolve/copy behavior. Preserve 640x528 logical EFB semantics. |
| Texture/sampler upload | `get_sampler`, `bind_texmap` | Reuse GX texture decoding in `gx_tex.cpp`; replace GL objects, sampler state, upload and padding operations. |
| Pixel pipeline state | `apply_state`, `setup_draw_state` | Translate GX BP state into GX2 state objects. Must preserve blend, depth, alpha test, scissor, cull and TEV semantics. |
| EFB copy / XFB output | `copy_convert`, `efb_copy_impl`, `efb_copy` | Dedicated GX2 workstream. Includes color/depth copy formats, scaling, destination memory and frame presentation. |
| Draw submission | `gx_draw`, `gx_flush`, `gx_flush_idle`, `gx_state_changing` | Preserve batching and flush boundaries; backend owns GPU command submission and synchronization. |

## Recommended extraction sequence

1. **Freeze the current behavior.** Build and run the desktop target before refactoring; retain a known-good baseline and a reproducible gameplay/frame test.
2. **Extract CPU vertex processing.** First move the pure component/color readers into a renderer-neutral translation unit; then move vertex structures, decode setup and transform in later steps. Do not change arithmetic, data layout or call order.
3. **Define a narrow draw packet.** The renderer-neutral side should produce a packet containing transformed vertices plus a snapshot/reference to the GX state needed for the draw. Avoid exposing OpenGL types in this contract.
4. **Wrap the existing GL implementation.** Make the current desktop renderer consume the packet through a backend interface. This is the regression checkpoint: desktop output must remain unchanged.
5. **Add GX2 resource/state implementation.** Implement EFB, texture/sampler resources, shader programs, pipeline state and draw submission in separate steps, each with a small validation target.
6. **Port EFB copies and presentation.** Do not treat frame presentation as equivalent to EFB copy; Wii GX copy behavior affects textures used by the game as well as the final XFB.
7. **Only then wire Wii U platform services.** VPAD input, audio output, timing, memory reservation and thread primitives are independent blockers and should not be hidden inside renderer changes.

## Constraints discovered in the current implementation

- The desktop renderer directly includes desktop GL headers and uses GL object types throughout the file. The Wii U Makefile excludes it and selects the separate GX2 backend; the remaining task is to converge shared GX semantics without coupling the native backend to GL.
- The current EFB is logically 640x528, while the presented XFB frame is tracked separately (default 640x480).
- The renderer uses framebuffer blits, multisample resolve, sampler objects, VAOs/VBOs, generated GLSL, texture mipmaps and readback/conversion paths. These have no safe one-line GX2 substitutions.
- `gx_tex.cpp` contains GX texture format decoding and is a better candidate for reuse than the GL texture upload code.
- `gx_fifo.cpp` already parses CP/XF/BP commands and calls renderer hooks. Its FIFO parsing should remain independent of GX2 API calls.
- `gx_shader.cpp` emits GLSL from TEV state. It is useful as a semantic reference, but GX2 requires native shader binaries/program setup; a GX2 shader generator or precompiled shader strategy remains necessary.

## Acceptance checks for the first code refactor

- Desktop build succeeds with the existing compiler/toolchain.
- The game reaches the same first playable scene as the baseline.
- Frame capture comparison shows no unexplained change in geometry, texture coordinates, TEV output, alpha, depth or EFB copy results.
- FIFO statistics and draw/flush counts remain stable for the same deterministic run.
- No OpenGL header or GL type leaks into the renderer-neutral translation unit or public backend contract.

## Progress

- [x] Extracted the pure GX component and color attribute readers into `src/runtime/gx_vertex_decode.cpp` with a public, GL-free declaration in `gx_vertex_decode.h`.
- [x] Moved the CPU-side `RawVtx` and backend-upload `Vtx` data structures into `src/runtime/gx_vertex_types.h` without changing their member order or dimensions.
- [x] Updated the desktop renderer to call the extracted helpers; all former local `read_comp` / `read_color` call sites now use the shared functions.
- [x] Added an opt-in focused test target (`-DBUILD_GX_DECODER_TESTS=ON`) covering numeric formats, RGBA color decoding and byte-pointer advancement.
- [ ] Build and run the focused test target and desktop game build; no compiler/test run has been performed in this environment yet.
- [ ] Extract `DrawSetup`, indexed attribute access and CPU transform/lighting into the renderer-neutral layer.

This is an incremental refactor only. An experimental GX2 backend, WUT RPX build path, VPAD GamePad input bridge and Cafe AX audio sink now exist. They are not yet feature-complete and have not been validated on Wii U hardware.


## Follow-up extraction completed

- Moved `LightP`, `ChanP`, and `DrawSetup` into `gx_vertex_pipeline.h`. These are now renderer-neutral data declarations shared independently of the OpenGL implementation.
- Moved per-channel GX lighting into `gx_vertex_lighting.cpp`. The function receives its light table explicitly instead of reading renderer-global state.
- Extended the focused test target to compile the lighting module and verify a basic ambient-plus-diffuse RGB/alpha case, as well as compile-time vertex/pipeline layout assertions.
- The remaining transform and texgen path still reads XF memory and the pipeline setup still reads GX state. Those are the next extraction boundaries; they have not been moved yet.


## CPU transform and texgen extraction

- Moved the CPU vertex transform, normal transform, viewport mapping, lighting dispatch, and texgen calculation into `gx_vertex_transform.cpp`.
- The new API receives `DrawSetup` and XF memory explicitly; it no longer reads `g_ds` or `g_gx` globals and has no OpenGL dependency.
- The focused unit test now covers an orthographic identity transform and passthrough texture coordinates.
- The transform currently preserves the desktop backend's clip-space viewport convention. A GX2 backend must deliberately map this result to GX2's viewport/clip conventions rather than assuming GL and GX2 coordinate conventions are identical.


## CP/XF draw-state extraction

- Moved per-draw CP/VAT/XF register unpacking into `gx_vertex_setup.cpp`.
- The setup routine now accepts CP registers, XF memory, XF registers, VAT index, and EFB dimensions as explicit inputs. The OpenGL renderer retains only the dirty-cache policy and passes its current state to the shared routine.
- This is the boundary needed for another platform backend to construct the same decoded vertex state without depending on the OpenGL renderer's globals.


## Vertex stream decoding extraction

- Moved direct and indexed attribute decoding into `gx_vertex_stream.cpp`.
- Indexed reads now go through a small address resolver callback. The desktop renderer supplies its current guest-memory mapping, while a Wii U runtime can provide a different address translation without importing OpenGL or the desktop memory layout into the decoder.
- Added tests for direct position attributes and indexed position attributes, including guest-address resolution and stream cursor advancement.


## Guest-memory mapping extraction

The runtime no longer assumes that a 4 GiB guest address space can be reserved at a hard-coded host virtual address. MEM1 (24 MiB), MEM2 (64 MiB), and the emulated 64 KiB locked L1 cache are held in a compact backing allocation. The translation helper maps cached addresses, uncached C/D mirrors, and the physical aliases used by DMA/cache paths into that allocation. The DOL loader validates each section and BSS range before copying. The guest_memory_test target checks the region boundaries and alias identity independently of the graphics backend.


## Native GX2 backend status

`gx_render_wiiu.cpp` currently compiles TEV GLSL through CafeGLSL, submits decoded vertices through GX2 fetch shaders/buffers, binds decoded GX textures and implements a basic TV scan-buffer path. It snapshots RGBA EFB copies only; packed/intensity/depth copies are explicitly rejected, and the DRC is not rendered. This is a functional starting backend, not a completed renderer.
