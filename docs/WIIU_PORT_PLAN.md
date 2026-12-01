# Wii U native port — engineering plan

This fork preserves the upstream static-recompilation project and its history. The goal of this branch is a native Wii U title distributed as an installable .wup package (not a vWii/WAD launcher). The RPX is an internal executable component, not the requested final deliverable.

## Baseline audit

The upstream runtime is currently a desktop host:

- `src/CMakeLists.txt` builds one `castlevania` executable, gathers every `runtime/*.cpp`, and links SDL2/OpenGL on Windows or EGL/OpenGL/pthreads on Linux.
- GX command processing is already separated from the emulated CPU in `runtime/gx_fifo.cpp`. It parses CP/XF/BP commands and sends vertex batches to the renderer through `gx_state.h` hooks.
- The renderer/platform boundary is declared in `runtime/gx_render.h`: context init/current/release, frame presentation and event polling. The current implementations are desktop GL in `gl_platform_sdl.cpp` and headless EGL in `gl_platform_egl.cpp`.
- `runtime/gx_render.cpp` remains the desktop OpenGL backend. `runtime/gx_render_wiiu.cpp` is an experimental GX2 backend using WHB scan buffers and CafeGLSL for generated TEV shaders. It supports initial vertex drawing, texture sampling, basic depth/blend state and RGBA EFB snapshots, but packed/depth EFB copies and DRC mirroring remain incomplete.
- `wiiu_input.cpp` already provides a VPAD GamePad bridge and `hle_input.cpp` polls it when servicing KPAD calls. Pro Controller/WPAD support and real-device validation remain outstanding.
- `wiiu_audio.cpp` already provides an initial Cafe AX voice sink for the recompiled 32 kHz stereo output. It folds stereo to mono and feeds a looping LPCM16 voice; TV/DRC routing, latency, clipping, and hardware playback still need validation.
- Guest memory now uses a compact 88 MiB + 64 KiB backing allocation and translates Wii MEM1, MEM2, uncached mirrors and locked L1 cache aliases. The former fixed 4 GiB host virtual-address reservation has been removed; the mapping is covered by a standalone test target. DOL section/BSS loads validate guest ranges before copying.
- The Wii U FIFO path disables the desktop GX worker and submits GX2 work on the emulated CPU thread; the host thread scheduler still uses `std::thread`, mutexes and condition variables, so its CafeOS behavior and TLS workaround require target validation.

## Porting milestones

1. **Build-system and platform isolation**
   - Add an explicit Wii U target/toolchain path using devkitPro `wut` and the CafeGLSL static portlib.
   - The current `src/CMakeLists.txt` still builds the desktop `castlevania` target and links OpenGL/EGL or SDL2; it is not yet a Wii U build configuration.
   - Stop compiling desktop SDL/EGL/GL sources for the Wii U target and keep desktop builds unchanged.
2. **GX2 graphics backend**
   - Continue the experimental GX2 renderer: complete packed/depth EFB copies, texture format fidelity, TEV edge cases and DRC mirroring.
   - Preserve the FIFO/GX interrupt synchronization semantics and validate on Cemu/hardware.
3. **Memory, OS and IOS compatibility**
   - Continue auditing guest-memory call sites and DMA/cache alias semantics now that memory uses a compact translated backing store; replace desktop-specific startup, file access and profiling APIs with CafeOS services.
   - Audit HLE filesystem/NAND/title paths and thread/interrupt behavior on the target.
4. **Input and audio**
   - Complete VPAD/WPAD input, including Pro Controller mapping, and validate button/stick semantics on hardware.
   - Validate and tune the existing AX voice sink's sample rate, TV/DRC routing, buffering, clipping and shutdown behavior on hardware.
5. **WUP packaging and validation**
   - Build the native Wii U executable as an internal RPX, then assemble the complete installable WUP title package with its code/content/meta layout and required title metadata. `tools/package_wup.py` builds the code/content/meta tree from the RPX and the user's prepared game dump, invokes NUSPacker, and writes the encrypted WUP Installer files into a single ZIP container with the `.wup` extension.
   - Keep the user's legally obtained WiiWare WAD and all extracted copyrighted game data outside the repository and outside distributable packages; the package must obtain/prepare game data from the user's own dump at runtime or through a documented local preparation step.
   - Define a dedicated Wii U title ID and package metadata rather than reusing the WiiWare title ID blindly.
   - Validate the resulting .wup structure and installation on hardware and/or Cemu under the appropriate homebrew environment; test boot, title screen, stage rendering, audio, input, suspend/resume and save persistence.

## Acceptance gates

- Desktop build and behavior remain intact.
- Wii U target compiles with the documented devkitPro/wut toolchain.
- A complete .wup package is generated and structurally validated; a standalone .rpx does not satisfy the delivery requirement.
- No SDL, EGL, desktop OpenGL or POSIX-only APIs are required by the Wii U target.
- The game reaches title screen and Stage 1 with working GX2 graphics, audio and controls.
- No WAD, extracted game content, copyrighted assets or generated game executable are committed to this repository.

## First implementation priority

Do not start by adding a superficial GX2 window/context shim. First isolate platform dependencies in CMake and define a target-specific memory/thread/audio/input layer. Then implement GX2 against the existing GX renderer contract, expanding that contract only where the current OpenGL renderer exposes desktop-specific assumptions.


## Required final artifact

The release target is **CastlevaniaReBirth-WiiU.wup**. A .rpx alone is not an acceptable release. The packaging stage must include the complete Wii U installable-title structure and metadata expected by the selected WUP packaging/install workflow. The title ID, product code, version, ticket/TMD generation, content encryption/signing requirements and install method must be explicitly settled and tested; none should be fabricated from the original WiiWare title ID. Do not include the original WAD, decrypted game content, or other copyrighted game assets in the repository or release.


### Local WUP packaging helper

`tools/package_wup.py` accepts the built RPX and the user's prepared `game/` extraction, generates a `code/`, `content/`, `meta/` tree with original placeholder artwork, invokes a separately installed NUSPacker, and writes a single ZIP container with the `.wup` extension. The common key and NUSPacker JAR are supplied locally and are never committed. This packages the title but does not prove that the game boots.
