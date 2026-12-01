# GX2 backend design notes

Status: an experimental GX2 backend is implemented in `runtime/gx_render_wiiu.cpp` and builds are being driven by devkitPro/WUT CI. It has not been validated on Wii U hardware and is not feature-complete; in particular, packed/depth EFB copies, half-resolution and intensity EFB copies, DRC mirroring, and edge-case TEV behavior remain incomplete.

## Existing reusable GX work

The current runtime handles much of the emulated GX command semantics independently of the desktop API:

- `gx_fifo.cpp`: parses FIFO opcodes, CP/XF/BP writes, display lists and primitive batches; raises PE draw-done/token interrupts.
- `gx_state.h`: stores CP, BP, XF memory/register state and exposes renderer hooks.
- `gx_tex.cpp`: decodes GX tiled texture formats and palettes to RGBA data.
- `gx_render.cpp`: decodes vertex streams, applies XF transforms/lighting/texgen on the CPU, tracks TEV state, and performs EFB copies.
- `gx_shader.cpp`: converts BP TEV state into generated GLSL. The TEV state interpretation is reusable, but GLSL source is not a Wii U shader binary. The Wii U backend compiles the generated TEV GLSL using the static CafeGLSL portlib (`libcafeglsl.a`) and uploads the resulting GX2 vertex/pixel shaders.

## Desktop API surface to remove from the target build

The current `gx_render.cpp` directly owns OpenGL objects and calls GL throughout the renderer. The calls fall into these functional groups:

| Current GL responsibility | Wii U backend responsibility |
| --- | --- |
| Shader compile/link and uniforms | Static CafeGLSL compilation, GX2 shader binding and uniform data upload |
| VAO/VBO and vertex attribute setup | GX2 fetch shader, vertex buffer and attribute formats |
| EFB color/depth framebuffer and MSAA | GX2 color/depth buffers and supported multisample configuration |
| Texture allocation, upload, sampler state | GX2 texture resources, texture upload and sampler state |
| Blend/depth/cull/scissor/viewport state | Corresponding GX2 pipeline and render state |
| Draw arrays/elements | GX2 draw calls using the decoded vertex batches |
| EFB resolve/readback and EFB-to-texture copies | GX2 surface resolve/copy paths preserving guest-visible formats and layout |
| XFB presentation | GX2 scan-buffer / TV and DRC presentation path |

The table is a responsibility map, not a claim that the APIs are one-to-one equivalents. The initial backend uses WUT GX2/WHB APIs and the static CafeGLSL portlib (`libcafeglsl.a`); exact state equivalence and supported formats still require hardware validation.

## Proposed separation

Avoid making a second copy of the entire GX implementation. Keep the platform-independent logic (FIFO, GX state, vertex decode/transform, texture format decode and TEV register interpretation) shared, and isolate GPU resource management and submission behind a backend boundary.

Candidate split:

1. `gx_render_core.cpp`: CPU-side GX semantics, decoded vertex representation, BP/XF interpretation and EFB copy bookkeeping.
2. `gx_backend_gl.cpp`: current desktop OpenGL implementation, initially moved with behavior unchanged.
3. `gx_render_wiiu.cpp`: current native GX2 resource creation, static CafeGLSL shader/fetch setup, state translation, draw submission and partial EFB/XFB operations. It remains incomplete and should be split further only after behavior is stable.
4. A small backend interface for init/shutdown, begin/end frame, state changes, texture upload/bind, draw batch, EFB copy and present.

This split should be done incrementally with desktop screenshots/regression runs after each extraction. Do not mix the refactor with GX2 rendering changes in one unreviewable patch.

## Correctness risks to test

- PE draw-done and token interrupt ordering relative to FIFO consumption.
- EFB color/depth copy formats, stride, source rectangle, destination address and mipmap behavior.
- TEV arithmetic, konst selection, texture/raster swap tables and alpha compare.
- GX texture wrap/filter/mipmap state and palette/TLUT handling.
- Depth compare/write, blend factors/equations, color masks, logic operations and scissor.
- 4:3 game image placement and TV/DRC output dimensions.
- Resource lifetime and synchronization between emulated CPU and GX worker. A desktop GL context cannot be assumed to map to GX2's command submission model.

## Immediate implementation sequence

1. Preserve the current OpenGL renderer as the desktop reference backend.
2. Introduce a backend interface without changing rendering behavior.
3. Move the current GL implementation behind that interface and verify the desktop build.
4. Complete and hardware-check GX2 initialization, clear/present, vertex fetch/draw, texture sampling and TEV.
5. Implement packed/depth EFB copy formats and TV/DRC presentation, then validate interrupt ordering and resource lifetime.
6. Only after graphics works, integrate the native input/audio/platform runtime and RPX packaging.

## Build constraint

The existing `src/CMakeLists.txt` compiles all `runtime/*.cpp` and links desktop GL/EGL or SDL2. A Wii U build must explicitly exclude `gl_platform_sdl.cpp`, `gl_platform_egl.cpp`, GLAD and the OpenGL renderer, and select the GX2 backend. The target must also resolve non-graphics portability issues in `runtime.cpp` (fixed 4 GiB guest address reservation, mmap/mprotect) and host threading before it can be considered a native RPX build.
