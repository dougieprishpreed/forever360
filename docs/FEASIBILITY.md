# forever360: feasibility report (phase 1)

Katamari Forever (PS3, BLUS30336) as native Xbox 360 homebrew on xSDK + vulkan4xenon, by static recompilation in
the manner of ps3recomp. Written 2026-11-17.

## Recommendation: go, with conditions

The game is a good fit, and better than the brief assumed in one important way: the PS3 PPU and Xenon are close enough
that the game's own PowerPC code can run almost unchanged instead of being lifted to C. The census below found
almost none of the instructions that behave differently in a Xenon title's 32-bit mode. That removes the biggest
performance risk for the PPU side. The SPU side is small (2 programs and 10 jobs, about 270 KB of code in all), and
the system-library surface is moderate (336 imports, most already in ps3recomp).

Five measurable conditions gate the expensive work. Each has a test that fails early and cheaply:

| # | Condition | How it's tested | If it fails |
|---|---|---|---|
| C1 | Guest memory can sit at its PS3 addresses in a 360 title (an identity window from 0x00010000), and the game's PowerPC code runs from the XEX image through thunks into host code | A small console probe XEX (one console run) | Fall back to lifted C with a base register; re-check performance (C2) before going on |
| C2 | The SPU work, lifted, costs at most about 2 Xenon hardware threads at 30 fps | Native per-job timing in the PC reference build, then one console micro-benchmark of a lifted job | Replace the heaviest jobs with hand-written VMX128 C, or cut work (fewer/lower-detail draws) |
| C3 | RSX command translation plus vulkan4xenon costs under ~8 ms a frame on one hardware thread | Draw counts from the PC build × vulkan4xenon's measured 1–2.3 µs/draw + translator cost | Replace the GCM path with a renderer fed by the game's own draw lists (GFX Scene2) |
| C4 | Every RSX vertex/fragment program translates and compiles with xost offline | Run all 278 program pairs (plus any generated at run time) through RSX→GLSL→SPIR-V→xost | Hand-fix the few that fail; xost's restrictions are known |
| C5 | Peak memory fits the title's 480 MB | Memory counters in the PC build, then console | Compress or downscale textures, stream movies |

**Status, 2026-11-18: C1 met on the console, with one change** (probe A run 2, docs/NOTES.md).
- **The change:** the window runs from 0x004B0000, not 0x00010000. The kernel or XAM holds 0x00010000–0x0006FFFF
  before the title runs. That range is the ELF header and `.text`, which runs from a copy in the title's `.jit` pool.
- **What still needs checking:** that the game never reads `.text` as data. The PC build (M2) checks it.
- **Results:** the re-hosted function's output matched the lifted C word for word, and it ran 102 times faster
  (170 ns against 17.4 µs a call).

## What the game is

| Item | Finding |
|---|---|
| Disc | BLUS30336, 4.6 GB; game data in `Katamari Forever [BLUS30336]/` (the brief named `game/`; nothing was moved) |
| EBOOT | Encrypted SELF; decrypted with the local RPCS3 (`rpcs3 --decrypt`, headless, no focus change). ELF64 BE, 6.99 MB |
| PPU code | `.text` 4.86 MB, 1,214,910 instructions, 16,347 functions (23,098 OPD descriptors); data 1.27 MB + 1.26 MB bss |
| Source paths in the binary | `d:/bn_kd/proj_us/...` (App/Game, LIB/GCL/GFX Scene2, GML math, nuSound2) |
| Assets | `kdp_ps3_os.DAT` 751 MB + `.TOC`: about 9,300 textures (`.gti`), 3,300 models (`.mdl`), 278 vertex and 278 fragment programs (`.vpo`/`.fpo`), motions, maps |
| Sound | `Sound/bgm/BGM.nub` 300 MB (ATRAC3plus streams), `Sound/se/*.nub` banks, `config*.bin` |
| Movies | 16 PAMF files, 3.6 GB, H.264 1920x1088 with ATRAC3plus audio |

## The SPU workload

### What exists

| Program | Size | What it does | Evidence |
|---|---|---|---|
| SPU ELF 0 `gcl_gcm_scene2_client` | 78 KB text, 43 KB bss | The SPU half of the graphics library's GCM job server: builds RSX command buffers from the scene's draw lists | `.note.spu_name`; `GFX_Scn2GCMJobServer.cpp` path in the PPU binary |
| SPU ELF 1 `bnusCoreSpu.elf` | 84 KB text | Bandai Namco's sound engine core (mixer, effects, reverb) | `.note.spu_name`; `bnusCore*` threads |
| 10 SPURS jobs (`JOBCRT Ver11`) | 3.2–25 KB each, about 85 KB in all | One serves `MonoMan` (the rollable objects) and one `MapData`; the "Penetrated Mono/Map Collision" messages point to object and map collision. The rest sit in one embedded-binary table with ELF 0 | Pointer tables in `.data` traced to their users (`tools/` scripts, work notes) |
| Firmware SPU code | | ATRAC3plus decoder (`libatxdec`, music), PAMF demux and H.264 (movies), SPURS kernel | RPCS3's SPU cache of the user's EU playthrough, matched to decrypted firmware modules |

Skinning is done in the RSX vertex shaders (the shader source strings in the binary), not on SPU.

### How heavy it is

Measured in RPCS3 0.0.43 on the user's PC (Ryzen 5 5500), EU release, the user's own settings with idle SPU spinning
turned off, per-thread CPU time:

| Thread | Rich level, rolling | Rich level, paused | "Danger" level, 186 m katamari |
|---|---|---|---|
| 5 × `gmpl_CellSpursKernelN` (the game's SPURS) | 151% of a core | 125% | 151% |
| PPU main_thread | 80% | 82% | 86% |
| PPU `Mode::Render::RenderThread` | 25% | 24% | 24% |
| ATRAC3plus SPU | 2.7% | — | 3.4% |
| rsx::thread (RPCS3's GPU emulation) | 99% | 98% | 99% |
| Frame rate | 30.0 locked | | 30.0 locked |

What this shows:
- The load is flat: a 186 m katamari in a late level costs the same as a 20 cm one in Rich level. The game sheds
  detail as the katamari grows.
- Pausing removes only a sixth of the SPU time, so most SPU work follows rendering (the paused world is still drawn
  each frame), not collision.
- These are RPCS3 host times, which include emulation overhead and polling. They bound the work from above but don't
  give a native cost. Condition C2 gets that number from native timing.

## Dependencies and coverage

336 firmware imports from 23 libraries (`work/imports_report.md`). ps3recomp defines 240 of them by name; the matching
is by name and undercounts.

| Library | Imports | State in ps3recomp | Plan for the 360 |
|---|---|---|---|
| cellSail (movie player) | 53 | Lifecycle only, finishes movies at once | Own player: movies transcoded offline at install, decoded natively |
| cellSpurs | 43 | Real scheduler with lifted SPU code; 6 entry points missing (queues, exit codes) | Port; SPU workloads run on host worker threads |
| cellSysutil, sysPrxForUser, sys_fs, cellGame, cellRtc, cellSysmodule, sys_io | 88 | Complete | Port (endianness and pointer width) |
| sceNp, sceNpTrophy, cellNetCtl | 43 | Offline behaviour | Offline stubs; trophies to a local file |
| cellGcmSys, cellResc | 39 | Complete, 5 missing | Port; feed a vulkan4xenon backend |
| cellFont, cellFontFT, cellL10n | 31 | Partial (7 font functions missing; l10n NIDs unresolved) | Port; FreeType or stb_truetype |
| cellAtrac | 15 | All-in-memory decode through FFmpeg | Native ATRAC3plus decode (FFmpeg's decoder is plain C) or offline transcode |
| cellAudio | 11 | Complete | xsdk audio feeder |
| cellJpgEnc, cellPhotoUtility | 10 | Encode not supported | Stub (screenshot export) |
| cellPamf, cellSync | 3 | Complete | Port |

Middleware inside the EBOOT: Bandai Namco nuSound2/bnusCore (PPU + one SPU program), the GCL graphics library (GFX
Scene2 with the GCM job server), GML math. All of it is ordinary game code to the port.

## Graphics through vulkan4xenon

vulkan4xenon (Vulkan 1.0 subset, 523/523 console checks; Dusklight runs on it) covers what this game draws: DXT1/3/5
textures, RGBA8 and 10-10-10-2 targets, up to 4 colour attachments, sampled D24S8 depth, MSAA, and shaders compiled
offline into a bundle keyed by SPIR-V. Its gaps that matter here:

- **No blending into float targets.** Check whether the game blends into FP16 targets; nothing in the shader strings
  suggests HDR.
- **Shader rules:** xost has no bitwise operations, 64 registers per stage, and known miscompiles (memory notes:
  second `length()`, `mat4` parameters). RSX programs are NV40-class and fit within this, but each one needs checking (C4).
- **Run-time shader compiling must not happen on the console.** ps3recomp's Vulkan path translates RSX programs to HLSL and
  then to SPIR-V through glslang at run time (20–150 ms per shader even on a PC). The game ships 278 program pairs, a
  closed set, so all of them go through translation offline and into vulkan4xenon's bundle.
- **CPU per draw:** vulkan4xenon measured 1–2.3 µs a draw on the console. ps3recomp's RSX command walker adds its
  own cost per draw on Xenon, which is unmeasured (C3).

ps3recomp's Vulkan backend is younger than its D3D12 one; the 360 needs a backend written against vulkan4xenon's
subset anyway, reusing ps3recomp's RSX state tracking and program decompilers.

## Memory

- The 360 title gets 480 MB of pages (xsdk HARDWARE.md, measured) and 767 MB of address space.
- The user's EU savestate holds 112 MB of non-zero memory (RPCS3 writes only pages with data). I haven't confirmed
  whether RSX local memory is in it; if not, main memory was at most 112 MB of its 256 MB at that point, with textures
  on top.
- On the 360 the guest's own memory and the GPU's copies of textures share one pool. A plausible budget: guest window
  ≤ 256 MB reserved, about 110–160 MB touched; textures in Xenos layout up to about 150 MB; code, runtime,
  vulkan4xenon and buffers about 40 MB. That fits, with headroom for streaming peaks. C5 replaces this estimate with
  measurements.

## CPU overhead on Xenon

The PPU and Xenon are both 3.2 GHz in-order, two-thread PowerPC cores with VMX. So the question is what the
translation adds.

**Lifted C as ps3recomp generates it today** (checked by lifting the whole EBOOT: 26,713 functions, 13 million lines,
1 GB of C, in 3 minutes): every guest register is a field of a context struct in memory, every compare rebuilds a CR
field in C, every load/store is a call. On a PC that's fine. On Xenon, which has no store forwarding, a register
written and read back soon after is a load-hit-store stall (40+ cycles). Expect 4–10x the PS3's time for PPU code
in this form. With codegen that keeps registers in locals (XenonRecomp-style), perhaps 1.5–2.5x. Either way the
main thread would be at risk.

**Running the game's own code** (re-hosting) costs close to 1x, because the instructions are the same. The census of
`.text` (`work/ppu_census.json`) shows what has to change:

| What | Count | Treatment |
|---|---|---|
| Record-form integer ops (CR0 from 32 bits in 32-bit mode) | 49 (`subf.` 37, `addic.` 12) | Rewrite each to the plain form plus `cmpdi` |
| Carry users | `srawi` 2,082, `subfic` 461, `addze` 185, `sraw` 91, `sradi` 88, other 16 | `srawi`/`addze` division idioms behave the same in both modes; check `subfic`'s operands one by one |
| CTR loops (`bdnz`/`bdz`, low word only in 32-bit mode) | 1,358 | Same result for 32-bit counts |
| `sc` (LV2 syscalls) | 392 | Branch to host HLE thunks |
| VMX | 117,930, all standard float/permute ops (`vmaddfp`, `vperm`, `vsel`, `lvx`, `lvlx`…), no integer multiply or sum ops | Run natively on VMX128 |
| r13 (360 kernel's register) | 0 uses | None |
| r2 (TOC) | TOC-based, as the PS3 ABI | 360 code leaves r2 alone |
| Indirect calls | 2,975 `bctrl`, 4,755 `mtctr` | Function descriptors (OPD) patched to host addresses; jump tables rewritten |

What makes it workable on xSDK: code executes only from the title's image (a `.jit`-style section reserved at
link time), so the game's `.text` is assembled into the XEX at a fixed offset from its PS3 address. Relative branches
then stay valid, and only absolute code addresses (OPD, jump tables, import stubs) are patched. Data stays at its PS3
addresses, which needs the identity window (C1). xsdk refuses `MAP_FIXED` mappings and newlib's heap starts at
0x00070000, so the window has to be reserved before the heap (or the heap moved): that is the first console probe.

**SPU code lifted to C** targets VMX128 (128 registers, like an SPU). Expect 2–4x an SPU's time per job: VMX128 has
longer latencies, and data comes through caches instead of the local store.

## CPU budget sketch

| Hardware thread | Work |
|---|---|
| Core 0, thread 0 | Game main thread (native PowerPC) |
| Core 0, thread 1 | RSX translation + vulkan4xenon submit |
| Core 1, thread 0 | Game render thread (native PowerPC) |
| Core 1, thread 1 | SPU workers (graphics jobs) |
| Core 2, thread 0 | SPU workers (collision, scene client) |
| Core 2, thread 1 | Audio (bnusCore mixer, ATRAC3plus), file streaming, movies |

Two threads on one core share it, so each gets roughly 50–70% of the core when both are busy. On the PS3 the main
and render threads shared one PPE in the same way, so the PPU side keeps its original budget. The SPU work goes
from 5 dedicated SPUs to about 2 hardware threads, and that gap is what C2 has to close.

## Media

- **Movies:** 1080p H.264 can't be decoded in software at 30 fps on Xenon, and xsdk has no hardware decoder. They are
  transcoded at install time from the user's disc to a codec that's cheap on Xenon at 720p or below (decoder chosen in
  phase 2 by a console timing). The movies are cutscenes; an occasional lower frame rate there is acceptable only if
  the user agrees.
- **Music/voice:** ATRAC3plus. Decoding natively costs about 1–3% of a core per stream; an offline conversion to
  ADPCM is the fallback.
- **Sound effects:** `.nub` banks (VAG and similar ADPCM), mixed by the bnusCore SPU program. That program, lifted or
  replaced by a native mixer behind the same interface, carries the mixing.

## Risks, ranked

1. **SPU cost on Xenon (C2).** The measured load is upper-bounded but its native value is unknown.
2. **Identity window on xSDK (C1).** If the kernel won't give the low addresses, every guest load and store needs a
   base register, which costs both speed and engineering.
3. **RSX path CPU cost (C3).** Depends on the game's draw count, which isn't measured yet.
4. **Re-hosting correctness.** Same ISA, but different ABI at the boundary (32-bit SVR4 host code vs 64-bit ELFv1
   guest frames), so every guest→host call needs a thunk. PC-side checks run under qemu-ppc64 (installed in the
   CTR360-XSDK distro).
5. **Video.** Needs a decoder that's cheap enough; resolution is the lever.

## Reproducing the findings

| Tool | What it does |
|---|---|
| `tools/imports_report.py` | Resolves imports and matches them to ps3recomp's sources → `work/imports_report.md` |
| `tools/spu_cache_scan.py`, `tools/spu_cache_owner.py` | Attribute RPCS3 SPU cache blocks to the game's SPU images and firmware modules |
| `tools/thread_cpu.py` | Per-thread CPU time of a running process, grouped by thread name |
| `tools/ppu_census.py` | Instruction census of `.text` → `work/ppu_census.json` |
| `deps/ps3recomp/tools/ppu_loader.py`, `extract_spu_images.py`, `ppu_lifter.py` | ps3recomp's own loader, SPU extractor and lifter |

`work/` and `deps/` hold generated files and clones; neither is committed, and no game data is.
