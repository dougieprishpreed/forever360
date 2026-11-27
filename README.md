# Katamari Forever for Xbox 360

`forever360` lets you play **Katamari Forever**, the PlayStation 3 game, on an **Xbox 360** as homebrew. It isn't an emulator or a remake. The game's own PowerPC program runs on the Xbox 360's CPU.

Nothing from the game is included here. You build the console files from your own copy of the game.

## Status

**Playable, but slow.** The opening, the save, the menus, the tutorial, the map screens and the levels all work on the console. Levels run at about 8 to 11 frames a second, where the PS3 holds a steady 30.

Most of the work now is speed. The bottleneck is the renderer, which turns the PS3 GPU's command stream into Vulkan. In the first level it spent about 80 ms a frame on the CPU, and the game's main thread spent most of its time waiting for it. The current builds split the renderer across two hardware threads and hand vertex data to the GPU as the game stored it; the next console runs will show how much that gains.

## What makes it different

**The PS3's own machine code, run natively.** The PS3's main processor (the Cell's PPU) and the Xbox 360's Xenon cores are both big-endian 64-bit PowerPC. Ports built with static recompilers usually translate every function of a game into C. forever360 doesn't do that for the main program. It loads the game's own compiled code from your EBOOT and runs it directly on the Xenon, with the game's data at its PS3 addresses. A census of the program's 1.2 million instructions found almost none that behave differently in an Xbox 360 title's 32-bit mode, and the few that do are fixed at load. At load the port also patches what has to change: each library import and system call becomes a call into the port's runtime, and each function pointer and jump table points at where the code now lives. In the first console test, a function run this way matched the translated C version's output exactly and ran about 100 times faster.

**The Cell's SPU programs, translated to C.** The Xbox 360 has nothing like the Cell's SPUs. The game's SPU programs and SPURS jobs (about 270 KB of code, including the sound engine) are translated ahead of time into C with VMX vector code. They then run on the Xenon's hardware threads.

**The PS3 GPU's command stream, drawn with Vulkan on the Xbox 360's GPU.** The game drives the PS3's RSX through GCM command buffers. The port walks that stream and draws with Vulkan. Vulkan runs on the Xbox 360's Xenos GPU through vulkan4xenon, an open Vulkan driver for that GPU. The game's 278 vertex and 278 fragment programs are converted ahead of time: decompiled from RSX microcode to HLSL, compiled to SPIR-V, then to Xenos microcode. The console runs no shader compiler while you play.

**Movies made to fit.** The disc's movies are 1920x1088 MPEG-2 with ATRAC3plus surround sound, which the Xbox 360's CPU can't decode in real time. They are re-encoded once, on the PC, to 960x544 MPEG-1 with stereo MP2: about 400 MB from 3.3 GB. On the console, the game's own movie calls are answered by a rewritten player.

**A PC build to check against.** The same sources also build for Windows, using ps3recomp's translated C. Console frames and timings are compared against that build, and a big-endian PowerPC Linux build runs the port's runtime under QEMU.

## What you need

- An Xbox 360 that runs homebrew (such as with ABadAvatar), with about 2 GB free on its drive.
- Your copy of **Katamari Forever** for PS3, the North American release (BLUS30336), as a disc dump. Its `EBOOT.BIN` has to be decrypted to an ELF (RPCS3's `--decrypt` does this).
- A Windows PC to build on, with Visual Studio 2022 Build Tools, LLVM (clang-cl), CMake, Ninja, Python 3 and FFmpeg.
- WSL (or Linux) with the xsdk toolchain, vulkan4xenon and glslang (`tools/xsdk/fetch_deps.sh`).
- A checkout of ps3recomp in `deps/ps3recomp`. `tools/build_pc.cmd` applies the patches in `tools/ps3recomp/patches` to it, and the console build uses the same checkout.

## Building

There is no installer or release yet, and building is still a developer's job. The pieces, each described at the top of its script:

1. Decrypt `EBOOT.BIN` to `EBOOT.elf`.
2. `tools/rehost_scan.py` finds everything the native code needs patched and writes `rehost.bin`.
3. `tools/lift_spu_jobs.py` translates the game's SPU jobs.
4. `tools/convert_movies.py` re-encodes the movies.
5. Make the shader pack. Run the PC build in Xenos mode to collect the game's programs, then use `tools/make_shader_pack.py` and vulkan4xenon's `build_shaders.py`.
6. `tools/xsdk/build_console.sh xsdk` builds `f360.xex` in WSL. It applies the patches in `tools/xsdk/patches` and `tools/xsdk/patches-v4x` to the xsdk and vulkan4xenon checkouts.
7. Copy everything to the console, for example as `E:\Apps\forever360`: `f360.xex`, `EBOOT.elf`, `rehost.bin`, and the game's `PS3_GAME` folder (with the converted movies) under `disc\`. Then start `f360.xex`.

`docs/PLAN.md` describes the design. `docs/NOTES.md` records every console run and what changed after it, newest first.

## Acknowledgements

- ps3recomp: the PS3 runtime, the SPU translator and the RSX draw engine and Vulkan backend this port builds on.
- xsdk and vulkan4xenon (xenosworks): the toolchain, the console runtime and the Vulkan driver, plus xost.
- RPCS3: EBOOT decryption, and the reference for how the PS3 behaves.
- glslang, pl_mpeg and FFmpeg.
- Namco Bandai Games, for Katamari Forever.

Never share your `f360.xex`, `EBOOT.elf`, `rehost.bin` or `disc` folder: they are made from your copy of the game. This project isn't affiliated with or endorsed by Bandai Namco or Microsoft.
