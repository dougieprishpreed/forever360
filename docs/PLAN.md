# forever360: phase 2 plan

Phase 1's report (docs/FEASIBILITY.md) recommends going ahead under five conditions (C1–C5). This plan orders the
work so each condition is tested before the work that depends on it.

## Architecture

```
 user's disc dump ──install──> decrypted EBOOT, converted movies/audio, original asset archives
                                   │
             ┌─────────────────────┼───────────────────────────────┐
             │ PPU code            │ SPU programs + jobs           │ RSX programs (278 pairs)
             ▼                     ▼                               ▼
   re-hosted PowerPC        lifted to C (ps3recomp           RSX → GLSL → SPIR-V → xost
   (game .text assembled    spu_lifter, VMX128 helpers)      (offline shader bundle)
   into the XEX; patched
   OPD/jump tables/sc)
             │                     │                               │
             └──────────┬──────────┴───────────────┬───────────────┘
                        ▼                          ▼
           HLE runtime (ps3recomp's libs,    RSX command translator
           ported to a BE 32-bit host):      → vulkan4xenon backend
           LV2, SPURS, cellFs, cellAudio,
           cellSail (own player), …
                        │
                      xSDK (retail kernel, RGH)
```

Two builds come from the same sources:
- **PC reference build** (Windows, clang-cl): ps3recomp's lifted-C path, as Ratchet's port does. It's the oracle for
  behaviour, the source of measurements (draw counts, SPU job times, memory, shader list), and the fastest place to
  debug the HLE runtime and renderer.
- **Console build** (xSDK): the re-hosted PowerPC code + the same HLE runtime and renderer. Its logic is first checked on
  the PC under qemu-ppc64 (CTR360-XSDK WSL distro), then on the console.

## Milestones

| # | Milestone | Done when | Gate |
|---|---|---|---|
| M0 | Project skeleton, tools, notes | Repo, docs, tools from phase 1 | — |
| M1 | **Console probe A**: identity window + re-hosted code | One console run logs: window at 0x00010000 reserved and committed; a re-hosted game function (pure math, GML) called through a thunk returns the same result as on PC; timing vs the same function lifted to C | C1 |
| M2 | PC reference build boots | Lifted EBOOT + ps3recomp runtime on Windows reaches the title screen | — |
| M3 | PC measurements | Draw calls/frame, per-SPU-program native time, memory peak, every RSX program seen, in Rich level and a late level | C2, C3, C5 inputs |
| M4 | Offline shader bundle | All RSX programs translated and compiled by xost; simulator check | C4 |
| M5 | Re-hosting toolchain | `tools/rehost.py` writes the patched `.text` as assembly; HLE thunks; runs under qemu-ppc64 to the game's first frame logic | — |
| M6 | SPU on host workers | Lifted SPU programs/jobs on VMX helpers; SPURS emulation; one console micro-benchmark of the heaviest job | C2 |
| M7 | vulkan4xenon backend | RSX translator draws the title screen on PC through vulkan4xenon's subset rules | C3 |
| M8 | First console boot | Title screen on hardware | — |
| M9 | Gameplay, audio, movies, saves | Rich level playable at 30 fps on console | — |

M1 and M2 don't depend on each other; M1 needs one console run by the user.

**M1 is done (2026-11-18).** Two console runs; the second met C1 with the window at 0x004B0000 (docs/NOTES.md).
- **Carried into M2:** trap data reads of 0x00010000–0x004B2938 in the PC build. A hit there means the game reads
  its own code as data, which the console's window doesn't cover.
- **Carried into M5:** console titles need forever360's xsdk patch, the `xsdk_title_preheap` hook.

## Working rules for this project

- Game data (disc dump, decrypted EBOOT, firmware modules, converted assets) is never committed or redistributed.
  `work/` and `deps/` are ignored by git.
- Test executables run hidden and muted on the user's PC; RPCS3 probes use a private config (`work/probe/*.yml`).
- Findings and decisions go to docs/NOTES.md as they happen.
