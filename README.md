# Katamari Forever for Xbox 360

`forever360` lets you play **Katamari Forever**, the PlayStation 3 game, on an **Xbox 360** as homebrew. It isn't an emulator or a remake. The game's own PowerPC program runs on the Xbox 360's CPU.

As far as we know, this is a world first: a retail PS3 game recompiled to run on the Xbox 360.

Nothing from the game is included here. You build the console files from your own copy of the game.

## Status

**Playable.** Levels run at about 20 frames a second, where the PS3 holds a steady 30.

## What makes it different

**The PS3's own machine code, run natively.** The PS3's main processor (the Cell's PPU) and the Xbox 360's Xenon cores are both big-endian 64-bit PowerPC. Ports built with static recompilers usually translate every function of a game into C. forever360 doesn't do that for the main program. It loads the game's own compiled code from your EBOOT and runs it directly on the Xenon, with the game's data at its PS3 addresses. A census of the program's 1.2 million instructions found almost none that behave differently in an Xbox 360 title's 32-bit mode, and the few that do are fixed at load. At load the port also patches what has to change: each library import and system call becomes a call into the port's runtime, and each function pointer and jump table points at where the code now lives. In the first console test, a function run this way matched the translated C version's output exactly and ran about 100 times faster.

**The Cell's SPU programs, translated to C.** The Xbox 360 has nothing like the Cell's SPUs. The game's SPU programs and SPURS jobs (about 270 KB of code, including the sound engine) are translated ahead of time into C with VMX vector code. They then run on the Xenon's hardware threads.

**The PS3 GPU's command stream, drawn with Vulkan on the Xbox 360's GPU.** The game drives the PS3's RSX through GCM command buffers. The port walks that stream and draws with Vulkan. Vulkan runs on the Xbox 360's Xenos GPU through vulkan4xenon, an open Vulkan driver for that GPU. The game's vertex and fragment programs, more than 500 of them, are converted ahead of time: decompiled from RSX microcode to HLSL, compiled to SPIR-V, then to Xenos microcode. The console runs no shader compiler while you play.

**Movies made to fit.** The disc's movies are 1920x1088 MPEG-2 with ATRAC3plus surround sound, which the Xbox 360's CPU can't decode in real time. They are re-encoded once, on the PC, to 960x544 MPEG-1 with stereo MP2: about 400 MB from 3.3 GB. On the console, the game's own movie calls are answered by a rewritten player.

**A PC build to check against.** The same sources also build for Windows, using ps3recomp's translated C. Console frames and timings are compared against that build, and a big-endian PowerPC Linux build runs the port's runtime under QEMU.

## What you need

- An Xbox 360 that runs homebrew (such as with ABadAvatar), with about 2 GB free on its drive (about 3 GB with the movies in all four languages).
- Your copy of **Katamari Forever** for PS3, the North American release (BLUS30336), as a disc dump.
- `f360.xex`, which you build yourself (below).
- 360convert, which prepares your game's files on a Windows PC.

## Preparing the game's files

360convert puts everything beside your `f360.xex` that the game needs.

1. Put your `f360.xex` in a folder named `forever360` beside `360convert.cmd`.
2. Run `360convert.cmd` and choose `EBOOT.BIN` in your game's `PS3_GAME\USRDIR` folder, or drop `EBOOT.BIN` on `360convert.cmd`.
3. Choose the movies: **English only** (the opening and 15 movies), or **all languages** (the opening and 60 movies, 15 each in English, French, Italian and Spanish). The movies differ only in their subtitles.
4. When it's done, copy the `forever360` folder to the console, for example as `E:\Apps\forever360` on a USB drive, and start `f360.xex`.

If it stops partway, run it again: it keeps what is done.

**Languages:** each language's movies are in their own folder under `disc\PS3_GAME\USRDIR\Movie`: `OsEn` (English), `OsFr` (French), `OsIt` (Italian) and `OsSp` (Spanish). You can delete the ones you don't use. For Spanish alone, keep `OsSp` and delete the other three. Keep `OPENING.pam` and `OPENING.mpg`: the opening plays in every language.

**The decrypted program:** `EBOOT.BIN` is encrypted, and 360convert holds no keys. It uses the `EBOOT.elf` you made for your build, from the `forever360` folder or from beside `EBOOT.BIN`. Without one, it offers to download RPCS3 from its official releases (37 MB), has it decrypt a copy, and deletes it again. You can also choose the `rpcs3.exe` you have.

360convert is plain Python: the official Python from python.org, FFmpeg, and the converter's own `.py` files. There is no `.exe` of ours in it.

The finished folder holds:

| File | Where it comes from |
|---|---|
| `f360.xex` | your build |
| `EBOOT.elf` | the game's program, decrypted (360convert) |
| `rehost.bin` | what to patch in it, found by 360convert |
| `disc\PS3_GAME` | the game's files, with the converted movies (360convert) |

The game adds a `gamedata` folder (your save) and log files when it runs.

## Building

Building is still a developer's job, and `f360.xex` is the only file it makes for the console. You need a Windows PC with Visual Studio 2022 Build Tools, LLVM (clang-cl), CMake, Ninja, Python 3 and FFmpeg; WSL (or Linux) with the xsdk toolchain, vulkan4xenon and glslang (`tools/xsdk/fetch_deps.sh`); and a checkout of ps3recomp in `deps/ps3recomp`. `tools/build_pc.cmd` applies the patches in `tools/ps3recomp/patches` to that checkout, and the console build uses the same one. Each piece is described at the top of its script:

1. Decrypt `EBOOT.BIN` to `EBOOT.elf` (RPCS3's `--decrypt` does this).
2. `tools/lift_spu_jobs.py` translates the game's SPU jobs.
3. Make the shader pack. Run the PC build in Xenos mode to collect the game's programs, then use `tools/make_shader_pack.py` and vulkan4xenon's `build_shaders.py`.
4. `tools/xsdk/build_console.sh xsdk` builds `f360.xex` in WSL. It applies the patches in `tools/xsdk/patches` and `tools/xsdk/patches-v4x` to the xsdk and vulkan4xenon checkouts.
5. `py -3.13 tools\convert360\build_360convert.py` makes the 360convert folder, in `work\convert360\release`.
