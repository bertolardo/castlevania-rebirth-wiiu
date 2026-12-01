# Wii U native port — engineering plan

This fork preserves the upstream static-recompilation project and its history. The goal of this branch is a native Wii U RPX application (not a vWii/WAD launcher).

## Baseline audit

The upstream runtime is currently a desktop host:

- `src/CMakeLists.txt` builds one `castlevania` executable, gathers every `runtime/*.cpp`, and links SDL2/OpenGL on Windows or EGL/OpenGL/pthreads on Linux.
- GX command processing is already separated from the emulated CPU in `runtime/gx_fifo.cpp`. It parses CP/XF/BP commands and sends vertex batches to the renderer through `gx_state.h` hooks.
- The renderer/platform boundary is declared in `runtime/gx_render.h`: context init/current/release, frame presentation and event polling. The current implementations are desktop GL in `gl_platform_sdl.cpp` and headless EGL in `gl_platform_egl.cpp`.
- `runtime/gx_render.cpp`, `gx_shader.cpp` and `gx_tex.cpp` implement the GX-to-OpenGL translation. A Wii U port needs a GX2 implementation of the rendering contract and of the GX state/shader/texture operations; simply swapping the window layer is not sufficient.
- Input is currently supplied by the SDL host layer and translated to Wii Remote / Nunchuk / Classic Controller reports by `hle_input.cpp`. A native build needs Wii U VPAD/WPAD input and a deliberate mapping for the GamePad and Pro Controller.
- Audio currently flows through the AX emulation/mixer and a desktop audio ring/device. The Wii U target needs an audio sink appropriate to Cafe/Wii U SDK APIs.
- `runtime/runtime.cpp` reserves a fixed 4 GiB guest address range and uses `VirtualAlloc` on Windows or `mmap`/ `mprotect` on Linux. That desktop memory model must be audited for Wii U compatibility before enabling the target.
- The desktop runtime uses standard C++ threads, mutexes and condition variables. Their availability/behavior with the chosen Wii U toolchain must be checked, and thread/context ownership in the GX worker must be adapted if necessary.

## Porting milestones

1. **Build-system and platform isolation**
   - Add an explicit Wii U target/toolchain path using devkitPro `wut`.
   - Stop compiling desktop SDL/EGL/GL sources for the Wii U target.
   - Keep desktop builds unchanged.
2. **GX2 graphics backend**
   - Implement the existing renderer/platform boundary for GX2.
   - Translate the emulated EFB, GX state, shaders/TEV, textures, copies, depth and presentation to GX2 resources and commands.
   - Preserve the FIFO/GX interrupt synchronization semantics.
3. **Memory, OS and IOS compatibility**
   - Replace or adapt the fixed-address guest memory reservation and platform-specific system calls.
   - Audit HLE filesystem/NAND/title paths and thread/interrupt behavior on the target.
4. **Input and audio**
   - Add VPAD/WPAD input and GamePad/Pro Controller mapping.
   - Route the existing AX output to a Wii U audio output path while retaining timing and buffering.
5. **RPX packaging and validation**
   - Produce an RPX and required content layout without bundling copyrighted game data.
   - Test boot, title screen, stage rendering, audio, input, suspend/resume and save persistence on hardware and/or Cemu where supported.

## Acceptance gates

- Desktop build and behavior remain intact.
- Wii U target compiles with the documented devkitPro/wut toolchain.
- No SDL, EGL, desktop OpenGL or POSIX-only APIs are required by the Wii U target.
- The game reaches title screen and Stage 1 with working GX2 graphics, audio and controls.
- No WAD, extracted game content, copyrighted assets or generated game executable are committed to this repository.

## First implementation priority

Do not start by adding a superficial GX2 window/context shim. First isolate platform dependencies in CMake and define a target-specific memory/thread/audio/input layer. Then implement GX2 against the existing GX renderer contract, expanding that contract only where the current OpenGL renderer exposes desktop-specific assumptions.
