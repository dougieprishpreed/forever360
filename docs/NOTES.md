# forever360: notes and decisions

Newest first.

## 2027-01-01: hw79 staged (pop-in: what appears large appears from up to 2.5 times as far, and fades in)

**The user on hw77** (hw78 not run yet): pop-in "was still quite noticeable"; to be removed as much as possible without costing performance.

**Why hw77's stretch did little** (its console log): it was at x1.00 in most 10 s windows of both levels. One late flip halved its limit and held it
for 20-120 s. It watched the walk, 5-14 ms there, but the late flips were the game thread's: 27-28.5 ms of game code in the outdoor level at 160-190
s. The time that thread sleeps for its vblanks is the measure: 14-16 ms a frame at 70-140 s, 4-9 at 240-360, 1-2.5 at 160-220; indoors 1.4-6.

**What pops** (0xB9BC0, read whole): an object of size ratio r to the katamari is whole to scale x (C + k1 R), gone at scale x (C + k2 R), scale = the
larger of r and 0.7. So everything from 0.7 up appears at one size on the picture, about 70-120 pixels, in a fade of half a radius or one: 0.1-0.2
s of rolling. Small things appear at about 25 pixels, which hardly shows; hw77 stretched those as well, and they are most of the objects.

**Now** (cellGcmSys.c, gcm_draw_dist_*):
- The far distance is stretched x1 to x2.5 and the 0.7 lowered by as much: the small things stay at the game's own distance, and what appeared large
  appears at down to 2/5 of that size. Object lists of both levels on the PC: x2 is 35% (27) and 75% (24) more objects in view, 1.3-1.4 draws each.
- The fade is at least the last 16% of the distance, also at x1: 4 radii instead of 1, 8 at x2.
- The stretch follows the time left: each 8 flips, the second worst of the game thread's sleep less 1.2 ms, and of 28 ms less the walk and less the
  worker. Over 1 ms left: up by at most 0.09. None left: down by up to 0.3. A late flip: down at once, then 2 s before more (up to 16 when it
  repeats), and slowly past the value that was too much. Less than 8 MB free: no more; less than 5: down.
- A level begins at x1.5, so things don't grow into view at its start.
- 0.7 is a constant two other functions read as well: the instruction at 0xBABE0 takes it from r2 + 0x1C (0x5CAD64), which nothing used (every
  instruction of both TOCs' code looked through). rehost.c patches it. The PC's lift is patched by hand: work/lift/ppu_recomp_000.cpp,
  func_000B9BC0, `vm_read32(ctx->gpr[2] + -0x41D8)` before the division becomes `+ 0x1C`; to be done again after a new lift.

**Settings:** F360_DRAW_DIST (percent, 250; 100: the game's own), F360_DRAW_DIST_FIXED=1 (that much always).
**Log:** "[draw distance] x now, on average, lowest to highest; room; held back by ...; flips late by them, by something else (hw79)".

**PC:** compiled; hidden runs of levels 24 and 27 (F360_FORCE_LEVEL=24 or 27, new, PC builds: the first story level becomes that one):
the stretch reached x2.5, no error, no draw lost; the game's draw lists hold 6,144 objects each and had 407 at most.
Not seen on the console yet. Staged XEX SHA-256
be11ccbbd011c3a084fdcb69087f32df46615ef3b1cc76e18696907861ee8008.

## 2027-01-01: hw78 staged (the blue flower grows and shrinks without a stall, the interface's letters checked whole)

**The user's run of hw77:** "All of the fixes are confirmed." Left: a tiny hitch as the blue flower is about to disappear, which they would like
gone, its growing and shrinking continuous; the level select's text still flickers or changes slightly.

**hw77's numbers** (work/hw78/console): 32.2 ms + 0.2 us x draws, 32.3 ms (31.0 fps) at 800 draws and 32.4 at 1,200, 26 windows of 478-1,258
draws. Nearly every 10 s of play has 98-100% of its flips at 2 vblanks; the worst 83% (1,060 draws), 88%, 90%. 4 vblanks or more: 0-2%. Busy a
frame in play: game code 19-26.5 ms, walk 4.5-21, backend 1-21, sound 7-17.5, flag waits 1-3.

**The flower's hitch.** It is two 880x880 DXT3 textures, 25 pixels wide at first, 2,493 at most, 42 at last (F360_SPRITE_LOG=2 traces every
interface sprite's size). Drawn small it reads reduced copies (hw74). Those were made all at once in the frame that first needed them, each texture
decoded whole and halved five times on the walk's thread, and given back after 120 frames without use, so the closing made them again: 168 ms
without a new picture as it opens, ~100 as it closes. Now (rsx_draw_engine.c, sps_*):
- Each DXT block is averaged straight into one texel (the sum of its texels' two-bit weights says where between its two colours the average lies; no
  palette, no loop for a block of one alpha). That is the copy a quarter the size; the smaller ones are halved from it.
- The half-size copy is made over the next frames, 12,000 blocks a frame, and sent to the backend in a frame of its own; the quarter-size one
  stands in for it till then. The flower needs it in its ninth frame, and has it in its sixth or seventh.
- Copies stay while their texture is drawn, so the closing makes nothing. No memory for the half-size one: done without for 1,800 frames.
- Against the old way on random blocks (DXT1, 3, 5): at most 1 of 255 apart halved once, 3 halved twice.

**The level select's letters.** A string's letters are six vertices each in one array, rewritten in place. Kept in the geometry heap, an array over
256 bytes was looked at one word of eight a frame and whole every 64 frames: a changed letter showed the old one for up to 8 frames, and where
none of the eight words changed, for up to 64. Arrays drawn without a depth test (the interface's), up to 8 KB, are now looked at whole each
frame: 6 KB a frame in the level select. The PC run found 2 there that the eight words had missed. Letters added to the font's texture after a
frame's first look at it: none in 4,000 later draws (F360_TEX_ROWS=2, PC builds only), so that is not a cause there.

**Log:** "(hw74) small sprites ... copies made N in X ms, the most at once Y ms (hw78)"; "[orec] ... (hw78) the interface's arrays looked at whole
... changed where the eight words had not".

**PC:** compiled, one hidden run to a level, no errors. Not seen on the console yet. Staged XEX SHA-256
3b869265a326f6339d49589500b402704ca814b0b152b9ada1362d00fe0925ca.

## 2027-01-01: hw77 staged (vertex values linked, the twice-a-second stall, green flashes, result screens, walls, draw distance)

**The user's two runs of hw76:** "I can declare the game fully playable". Performance very good but for the late game when large. Still wrong:
previews (flickering on the pause screen) and balloons miss pieces, the outdoor beacon is black, single letters of the level list blink out,
green flashes from about the beacon on (both boots), small black rectangles in the opening video and the blue spiral (second boot only), walls in
front of the katamari vanish whole, the new katamari is missing on the King's result screen and when it is shot to Stardust, the rainbow is slow
on the outdoor level only. Some levels' objects appear close in front; the book's opening effect may be wrong (no capture).

**hw76's numbers** (work/hw77/console; f360.prev.log is the first boot): 27.6 ms + 9.8 us x draws, so 35.4 ms (28.2 fps) at 800 draws and 39.4 at
1,200; second boot 29.1 + 6.2, so 34.0 (29.4) and 36.5. Outdoor play: 86-94% of flips at 2 vblanks, 0-1% at 3, 6-12% at 4 or more; its end 15 fps at
1,510 draws. Indoor: 30-31 fps, 21.8-28 late. Walk 20-27 ms (peaks 42-56), the game 19-26, backend worker 13-18, sound 15-18.

**Missing pieces, the black beacon, letters, black rectangles: one cause.** GLSL programs are paired by location. Every vertex program sent 13
values to the pixel program, which had registers reserved only up to its own last location (4-12). The console wrote the rest over the first
registers of pixels still being worked on: their colour became 0, 0, 0, 1 and their texture coordinates 0. Nothing like it can show on a PC.

- xsdk patch 0013: `pack_locations`, a location is a linkable semantic and takes the lowest free register.
- vulkan4xenon patch 0005: each pair goes through `xsdk_shader_link`; tools/build_shaders.py has `--pack-locations`. The bundle is made again.
- Values sent: 13 before; now 3 for previews, beacon and text, 4 for the world, 1 for the passes after it. That is less GPU work as well.
- Checked over all 65,036 pairs of the bundle: nothing sent outside a program's registers, nothing it needs left out; the same instruction counts.
- hw76's theory (the compiler's wait for textures, patch 0011) was wrong: the pieces were still missing. The patch stays, it does no harm.

**The stall, twice a second** (the flips at 4 vblanks or more, and the slow rainbow). The draw records (hw70) were thrown away together when one of a
draw's texture offsets, its scissor or its viewport changed. Those are now sent late, outside the record's identity. F360_OREC_LATE=0: as before.
A PC run that compares every draw (F360_OREC=2): 744,254 draws, no difference but 3 textures, not explained (likely remade between the two looks).

**Green flashes.** When the game is late the last picture is shown again, and by then the next frame was being drawn in the same memory. It is held
back while the next frame is in it, for 3 s at most; "last picture shown again N times, held back M" in the log.

**Result screens.** The game draws the new katamari into a picture in main memory (640x360) and reads it as a texture; ours stayed on the GPU. Such
pictures are stored for the game before the label, reference or flip that says they are done. F360_MAIN_TARGETS=0: as before.

**Walls.** The game clears the stencil, draws a disc of ones around the katamari and then the wall where there is no one. It never sets the stencil
write mask, which is 0xFF after a reset; ours began at 0, so the disc was never written. Both faces' reset values are set now.

**Draw distance.** The game shows an object whole up to (camera to katamari) + R x k1, and not at all past + R x k2 (R: the katamari's radius; both
times the object's size against the katamari's), EBOOT 0xB9BC0. k1 and k2 come from a table by level and size (0x583C80, read by 0x14E578); in many rows
they are half a radius apart, so things appear all at once. While the walk's thread has time left the table's rows are stretched, far up to 1.35
times and near by half as much (a wider fade): a little each flip, back towards the game's own values above 24.5 ms a frame or after a late flip,
never under them. F360_DRAW_DIST=100: the game's own; "[draw distance]" in the log.
By hw76's log the walk takes 14-19 ms at 550-750 draws and 23-26 at 1,000-1,200, so the stretch belongs to the lighter parts of a level. A late flip
halves what may be stretched for 20 s, then 40, up to 2 minutes; menus and loading (under 160 draws) go back to 1. Levels that draw everything already
(the Cosmos, 100 radii; the storybook map, 40-55) are left alone. Checked on the PC: 217 rows found, the level's number read, the control rising in
play and not in menus. Not checked: what it adds in a level that uses it, as the PC route only plays a Cosmos level.

**To look at on the console:** previews and balloons, the beacon, the level list's letters, black rectangles in the opening video, a wall in front of
the katamari, green flashes, the result screen and Stardust, the rainbow's speed, objects appearing in the outdoor level, and a capture of the
book's opening effect if it still looks wrong.

## 2027-01-01: hw76 staged (hidden pixels skipped, the last copy left out, letters, the compiler's wait for textures)

**The user's run of hw75:** both test levels. Sound perfect, stars and spiral right, no magenta. "Performance is great now on these test
levels", but it clogs up when many small objects are picked up quickly by a large katamari, and at the first level's end. Still wrong:
the heart beacon of the outdoor level is black (the indoor one purple), previews and the balloons on the map's side miss pieces, the
rainbow is slow (its sound less far off). Wall cut-outs not tried. Seen by the user: the rainbow was at full speed before the builds that
fixed the blue flower.

**hw75's numbers** (work/hw76/console/f360.log; 29 windows of play, 427-1,445 draws): 28.9 ms + 7.1 us x draws, so 34.6 ms (28.9 fps) at
800 draws, 36.0 (27.8) at 1,000, 37.4 (26.7) at 1,200. hw74: 38.1, 41.7, 45.3. Most windows of play have 88-100% of their frames at 2
vblanks; no block of sound was late. At about 1,050 draws: walk 20-22 ms, t1's code 18-26, flag waits 2.3, backend 14-17, GPU 26-28.
The GPU is now the nearest limit, and the second level's end (1,500-1,800 draws) has walk 33.7, backend 31.2, GPU 39.9.

**Hidden pixels.** The Xenos skips a hidden pixel before its fragment program only through its hierarchical depth buffer, which bounds
the depth only after a resolve that clears all of it. Since hw19 the game's depth clear was a quad inside the pass, so the buffer was never
on: both world passes shaded every hidden pixel (8.2 and 3.2-7.2 ms of the GPU in a traced frame).

- The world pass clears its depth as it begins (VK_LD_DEPTH, rsx_vulkan_backend.c). F360_DEPTH_LOAD_CLEAR=0: as before.
- xsdk patch 0012: the buffer is kept while other tiles are drawn to (the blur passes), so the second world pass has it too.
- vulkan4xenon patch 0004: a command buffer's last pass no longer clears early a depth it stores.
- "flips N: hidden pixels (hw76)" counts the clears and the depth states with and without the buffer.

**Copies.**

- The frame's last draw copies the finished picture to the display buffer, mixed with a colour when the game fades. With no fade it is a
  plain copy (1.7 ms): it is held back and the picture's own target presented (eng_lc_hold, rsx_draw_engine.c). Anything but the flip
  coming next has it drawn after all. F360_LAST_COPY=1: always drawn.
- A blend of one and zero is no blending for the first draw that covers a target, and the present no longer clears what it covers:
  about 0.5-0.75 ms.

**Letters.** Each name that pops up adds letters to a 1 MB texture, which was hashed, copied and made again whole each time: the slowdown
after many quick pick-ups. Only the changed rows are sent now. F360_TEX_ROWS=0: as before; 2: compared (2,534 comparisons on the PC, no page missed).

**The black beacon and the previews' missing pieces (not confirmed on the console yet).** xsc put the wait for a texture read on the first
instruction that needs it, with plain ones before it in the same clause. 77 programs had that, the beacon's and the alpha-tested previews'
among them. xsdk patch 0011 and vulkan4xenon patch 0003 put it on the first instruction after the read, and the shader bundle is made
again. hw74's second drawing of the previews is gone: it had not helped.

**The rainbow.** It is drawn in the second world pass as point-sampled, clamped sprites. hw71 smoothed every such sprite for the flower,
the rainbow's too; now only the interface's vertex program is. By the logs the rainbow never ran at full speed from hw70 on:

| | hw70 | hw71 | hw72 | hw73 | hw74 | hw75 |
|---|---|---|---|---|---|---|
| frames a second at the first level's end | 12-13.5 | 19.3 | 6-8.5 | 12-14 | 18-19 | 24-28 |
| its pass, ms of the GPU | 13.5 | 7.9 | 87 | 12.0 | 10-12 | 8.8 |

hw72's sixteen reads a pixel were the flower fix that did slow it, and went in hw73. Logs before hw70 were not compared.

**Checked:** hidden runs into a level on the PC: the last copy left out in every frame (300 of 300 a window, none drawn late), the depth cleared by
its pass once a frame, the picture right. Nothing of hw76 has run on a console yet.

**To look at on the console:** both RoboKing levels; previews and balloons, the outdoor beacon from afar, name pop-ups when much is picked up
quickly, the rainbow, a wall in front of the katamari.

## 2027-01-01: hw75 staged (the sound waits for its blocks, native sound loops and matrix jobs, one-copy textures, magenta; 360convert)

**The user's run of hw74:** both test levels. The doors no longer slow the level down; the spiral's corrupted pixels are gone. Not yet 30
fps. Music and effects crackle whenever the frame rate drops. Still to do: the rainbow at a level's end is slow (its sound ends
first), the spiral a little slow with small dark squares on its right side, a black heart beacon, object previews dropping pixels,
white and green blocks at the stars of the first results screen, and for moments a magenta box behind the size indicator's icon
and the King's head.

**hw74's numbers** (work/hw74/console/f360.log; 29 windows of play, 534-1,482 draws): 23.5 ms + 18.2 us x draws, so 38.1 ms (26.3
fps) at 800 draws, 41.7 (24.0) at 1,000, 45.3 (22.1) at 1,200. hw73: 41.1, 43.7, 46.1.

| draws | windows | 2 vblanks | 3 | 4+ | walk | t1's game code | flag waits | syscalls | jobs | backend | sound |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 400-800 | 27 | 86% | 12 | 2 | 14.0 ms | 21.2 | 6.1 | 5.8 | 5.9 | 7.8 | 17.0 |
| 800-1,000 | 20 | 72% | 22 | 5 | 28.4 | 24.3 | 7.3 | 12.7 | 6.3 | 12.1 | 27.2 |
| 1,000-1,300 | 11 | 58% | 33 | 9 | 30.1 | 25.7 | 9.3 | 9.6 | 7.9 | 16.7 | 25.7 |
| over 1,300 | 7 | 53% | 33 | 15 | 37.5 | 22.9 | 11.2 | 11.4 | 7.9 | 23.6 | 33.9 |

**The crackle.** The sound engine took 4.6 to 6.1 ms for each 5.33 ms block in the crowded level. The mixer took a block when the device
had room, finished or not, so a late one became a hole and its samples landed on a later block, with 43 ms of finished sound
still waiting in the device. Now:

- A block is taken once the guest has written it (marks in every 128 bytes), while the device has sound left (cellAudio.c,
  AUDIO_WAIT=0: as before). "[cellAudio] the last 1875 blocks (hw75)" counts what was late or missing every 10 s.
- The sound engine's inner loops are native (console/native/f360_sound.h, f360_native_sound.c): resampler, mix, volume, pan, clip,
  ADPCM, clears, about half its time. F360_NATIVE_SOUND=0: lifted; 2: compared; F360_NATIVE_SOUND_OFF=<addresses>.
- No job worker runs beside the sound engine any more (SPURS_JOB_WORKERS 3, was 4). The mixer runs above the worker on its
  hardware thread, and the game's own thread priorities count on hardware thread 1 (they all ran at 0).

**The main thread's flag waits.** Workers ran below everything else, and the last job of a list often sat in one that had been
stopped for milliseconds. They run above the others now (F360_JOB_PRIO=-2: as before), are woken one per piece of work, and the
one on the main thread's hardware thread takes work only while the main thread waits.

**Images 8, 7 and 2 natively (f360_mtx.h, f360_bind.h, f360_native_jobs.c):** the jobs that build matrices, about 15 ms a frame summed in
the crowded level. F360_MTX=0: lifted; F360_MTX_CHECK=1: both, compared.

- A PC level: 145 jobs of each image against the lifted job, none different (worst 4e-7).
- That level has no bound nodes, so image 2's bindings were checked on 48 made-up skeletons against the original SPU code in an
  interpreter (work/hw75/spusim.py, bind_test.py): worst 2.2e-4. It found one term the native aim lacked: the job multiplies a 3x3
  as a 4x4 whose fourth row is another matrix's first.
- **SPU job arguments:** after the buffers' words comes a word with one byte per input list from the lowest; its low nibble is where in
  the first 16 bytes the list starts (DMA is 16-aligned, lists start at any 4). Without it image 8 was wrong in every job.
- promote_regs.py must run with hw58's options: `--barrier --skip=work/prm_skip58.txt` (sound), `--skip=work/prm_skip58_jobs.txt`
  (jobs), after `--restore` and native_jobs.py. Without them the sound engine hangs.

**Textures drawn small read wrong on the console.** The beacon's 256x1024 layers go black from about 5 texels a pixel, though the game
samples the largest copy alone. Very likely the previews and planets, the spiral's squares and the stars' blocks too.

- Where the game samples one copy, only that one is made (less memory, less to upload: 124 textures in the PC level), and the GPU gets
  its own "base level only" filter (tools/xsdk/patches/0010, rsx_draw_engine.c).
- The boot card draws test textures small both ways ("small textures (hw75)") and falls back to copies picked by size if one copy
  still reads wrong. F360_TEX_LEVELS=0/1/2: one copy, by size, as before.

**The magenta boxes were missing memory, not wrong pictures.** In the crowded level about 350 texture allocations failed (flips 20,100 to
23,900, 0 to 3 MB free), and the stand-in was magenta. A draw whose texture can't be made is now left out until it can be; the
count is in the "textures kept as" line. The one-copy rule should free enough that it is rare.

**Does the game cut a hole through walls?** It has one: captures 20981 and 21177 of a RoboKing level clear the stencil, draw an unseen disc
around the katamari (about 424 pixels' radius at 1280x720) and then one object tested against it. No hole shows in 20981's picture.
Whether ours draws it wrong or the game cuts only some objects isn't known yet. A screenshot's draw list now has each draw's
stencil settings: one with a wall in front of the katamari settles it.

**360convert fetches its own decrypter.** With an EBOOT.BIN it offers to download RPCS3 (pinned version, size and SHA-256 checked), makes
EBOOT.elf with it and deletes it again; choosing one's own rpcs3.exe stays. The user still supplies everything from their own copy.

**Not checked:** hw75 has not run on a console. 360convert's steps were run one by one, not as a whole from its menu.

**To read first in hw75's log:** "the last 1875 blocks"; flag waits (9.3 ms at 1,000-1,300 draws); sound (25.7); jobs (7.9); "small textures
(hw75)"; the draws left out; free memory in the crowded level.

## 2026-12-31: hw74 staged (the slowdown that never ended, texture churn, new letters, the flower; 360convert)

**The user's runs of hw73:** two. The first, the baseline (the crowded indoor RoboKing level). The second, a large outdoor
level and then the baseline again. The outdoor level was nearly perfect until its doors opened at the first target size, then
slow to its end whatever was in view; the baseline after it was slow from the start, with the music breaking up and at times
playing slower. From here on **these two RoboKing levels are the test levels**; the rest of the game comes when both are right.
The corner triangles are gone. Left: corrupt pixels for a moment as the blue flower opens and closes; pieces of the rotating
previews and planets flicker.

**hw73's numbers** (work/hw73/console: f360.prev.log is the first run, f360.log the second).

| | windows | draws | fit | at 800 draws | at 1,000 | at 1,200 |
|---|---|---|---|---|---|---|
| baseline, first run | 13 | 435-1,168 | 30.9 ms + 12.7 us x draws | 41.1 ms (24.3 fps) | 43.7 (22.9) | 46.1 (21.7), just past the windows |
| second run, both levels | 18 | 406-1,022 | 15.9 + 52.9 | 58.2 (17.2) | 68.8 (14.5) | not measured |

- hw72 in the same level: 44.3 ms at 800 draws, 45.5 at 1,000.
- Frames of 400+ draws in the first run, by vblanks: 2 or fewer 56%, 3 38%, 4 or more 6% (hw72: 47.8, 39.4, 12.9). In the
  second run after the doors: 30, 42, 28; in the baseline after it 21, 30, 49.
- Limits in the first run, ms a frame, 31 windows of 853 draws on average: the walk 26.0 (hw72 38.9); t1's game code 25.0, flag
  waits 11.2, syscalls 4.5; jobs summed 6.5; backend worker 12.4 (21.9); sound 17.5; the GPU 27-30 in most windows.

**Why it stayed slow: the replay's geometry heap leaked (rsx_orec.inc.h).** Arrays given back wait in a list until the GPU is done
with them. When the list was full, or the tables were emptied at a level's change, their places were dropped and never came back.
With enough of the heap gone, every new array searched the whole map, failed and emptied the tables again, each time losing
more. The outdoor level's second area starts it, and nothing but a restart ended it. A full list now frees what the GPU is done
with, or waits; emptying the tables gives every place back. "geometry heap (hw74)" reports the KB lost, which must stay 0.

**The second cause: textures made and given back all the time.** The doors took about 17 MB of the platform's memory at once, and
from then on textures were given back for want of memory and made again, 300-470 in 600 flips. Each creation, upload and
release drained the backend's thread, and each one took whole 64 KB pages (383 textures: 19.3 MB as drawn, 28.4 as allocated).

- Creation, upload, release and the depth-as-colour copy go through the queue, in order with the draws (rsx_be_thread.c).
  Rows are decoded straight into it. F360_TEX_QUEUE=0: as before.
- A texture given back is freed when the GPU is done with its batch; nothing is flushed for it.
- Textures share 256 KB blocks in 4 KB pages (vk_tp_*, F360_TEX_POOL=0: off).
- F360_TEX_HOLD is 12 (16), and the blocks' free room counts as free while the platform keeps 6 MB.

**The font's texture: new letters came late, and each one cost a wait.** 1024x1024, 1 MB. The write tracker leaves a page alone
once it has been written eight times, and thirteen of the font's were by the first menus; then only the samples (64 bytes in
2 KB) or its turn to be read whole, every eighth frame, showed a new letter. In PC runs with the replay on "Load this data?" was
drawn as "oad t s data"; with everything drawn the ordinary way it was whole. This is very likely the titles' and the level name's
one blink as they first load.

- A page written often is tracked again after 128 frames (eng_wt_cool).
- A texture whose pages are known to be written is read whole at once.
- It is made anew, not rewritten in place, with 6 MB or more free: vulkan4xenon rewrites an image only once the GPU has
  finished with it. hw73's level: 20-35 changed textures in 600 flips at 15-31 ms each, about one hitch a second.

**Image 4's job natively (console/native/f360_ray.h):** the 36-45 small collision jobs of a crowded frame, the largest part of what
the main thread waits for (~9.6 ms). Four triangles at a time in VMX. 40,000 jobs under qemu and 53,813 in a PC level against
the lifted job: none different. F360_RAY=0: the lifted job; F360_RAY_CHECK=1: both, compared. Expected 8-10 ms a crowded frame
off the main thread's waits, not measured on the console.

**Quick jobs (cellSpurs.c):** a run of one or a few cheap jobs is walked by the thread that adds it.

**The flower.** hw73's test for it never matched in a level: it compared the hash of the whole vertex program memory, which holds
what earlier programs left. The interface's program is now known by its own words (ENG_SPRITE_VP BE059D79, found with
F360_SPRITE_LOG=1; the only program that draws 2D sprites from the boot into a level). A sprite shrunk to 2.5 texels a pixel or
more reads a copy of its texture halved 1 to 5 times, alpha-weighted, by the ordinary program; hw72's averaging program is gone.
F360_SPRITE_SMALL=0: off.

**The previews' missing pieces: cause not found.** In the screenshot the broccoli loses 22-33 pixels a frame on two triangles of its
stem. Ruled out: its texture, vertices and programs, the vertex cache, the replay, NaN, culling, and the coarse depth left by the
frame before (simulated, and by the driver's code). Two changes for it:

- **A real fault fixed, maybe not this one:** the preview clears only its own square of the depth; the backend had no such call, so
  the whole screen's depth was cleared. It now clears the square (vk_eng_clear_depth_stencil_rect; F360_ZCLEAR_PART=0: as before).
- What tests and writes depth in that square is drawn twice; the second time can only fill what the first one lost.
  F360_PREVIEW_TWICE=0: once.
- **A screenshot's four frames now differ there:** 1 as in play, 2 drawn once, 3 the mask without its depth write, 4 the object with
  the depth test always passing. The draw list names the variant. A screenshot of a preview with pieces missing tells which step
  loses them.

**360convert (tools/convert360).** The same scheme as the other xSDK ports: 360convert.cmd, python.org's signed Python, ffmpeg and
our .py files, no program of ours. It asks for EBOOT.BIN, then for English only (OPENING and 15 movies) or all languages (OPENING
and 60), and fills the forever360 folder: EBOOT.elf, rehost.bin, disc\PS3_GAME. f360.xex is the only file the build makes.

- It holds no keys. EBOOT.elf comes from the forever360 folder or from beside EBOOT.BIN; without one, the player's RPCS3 decrypts a
  copy (--decrypt). The result is checked by a hash of the program's loaded segments.
- A second run goes on where the first stopped.
- Tested with the game's own files and its animated icon in the movies' place: English with RPCS3's decryption, then all
  languages on top (45 more). EBOOT.elf and rehost.bin are byte for byte the staged ones. No window took the focus. The real
  movies were not converted again (the originals are gone); the ffmpeg command is the one that made the staged ones.

**Checked on the PC:**

- pc74a: F360_OREC=2 with textures forced out after two frames idle, 12,000 flips: 320,498 stretches compared, none different; no
  texture failed; 0 KB of the heap lost.
- pc74b, pc74c: into the level, no halt; the sprites' smaller copies made and drawn, previews drawn twice.
- pc74d (the staged code): "Load this data?" whole a moment after the dialog opens; five of the six runs before it, the ones with
  the replay on, had lost letters there.
- **Not known until the console runs it:** every speed above, the flower, the previews, memory after the outdoor level's doors.

Staged: E:\Apps\forever360\f360.xex (work/hw74/f360.xex, SHA-1 8014acb5c72fe55b17c6f5777de60811d54bb600).

**For the console run:** "geometry heap (hw74)": 0 KB lost. "texture memory (hw74)" and "textures through the queue (hw74)":
could not be made 0. "[limits]": flag waits down from ~11, the walk level through the doors. "texture uploads: contents
changed": its seconds down from 0.5-0.8.

**Next limit:** the main thread's own code, ~25-28 ms in crowded frames; then images 7 (4.3 ms) and 5 (1.5) of its waits.

## 2026-12-30: hw73 staged (the black corners and the rainbow slowdown; the replay finds a draw by where it starts)

**The user's run of hw72:** the flower is right when small. New: a tiny black triangle in a corner of the flower, the NAMCO
logo and the menus' textures; and a heavy slowdown while the King's rainbow is large. Faster again in play; crowded areas still
too slow. The user tests the same heavy level each time. The Cosmos titles no longer flicker (they and the level's name blink
out once as they first load, very minor); the storybook map walks perfectly, and has for many builds.

**hw72's numbers** (work/hw72/console/f360.log, survey2, 13 windows of 416-1,043 draws): 39.5 ms + 6.1 us x draws.

| draws | hw69 | hw71 | hw72 |
|---|---|---|---|
| 800 | 63.1 ms (15.8 fps) | 47.7 ms (21.0) | 44.3 ms (22.6) |
| 1,000 | 74.3 (13.5) | 52.6 (19.0) | 45.5 (22.0) |
| 1,200 | 85.5 (11.7) | 57.6 (17.4) | 46.8 (21.4), past the windows measured |

Frames of 400+ draws by vblanks, hw72 (hw71): 1 0.1% (0), 2 47.7% (30.2), 3 39.4% (47.0), 4 6.7% (14.5), 5+ 6.2% (8.3).
Limits, ms a frame over 32 level windows: the walk 38.9 (45.9); t1's game code 25.6, flag waits 11.8, syscalls 11.5; jobs
summed 7.1; backend worker 21.9; sound 20.2. GPU 36.3 a present at 979 draws (28.9 at 1,007 in hw71).

**hw72's averaged sprites caused both new faults.** Every sprite read its texture sixteen times: the interface pass went from
2.2 to about 10 ms, and the rainbow's pass took 87 ms.

- A sprite is averaged only when it is shrunk to 2.5 texels a pixel or more (eng_sprite_pick), with eight reads instead of
  sixteen. Any other sprite has its plain program and one linear read, as in hw71.
- The triangles: the last pixel groups of an averaged draw go wrong when the next draw changes the pixel program. Why isn't
  known; the fix avoids those programs for the interface, and doesn't cure it for a sprite that is still averaged.
- Pack: 529 programs, 600 containers.

**The replay's key held what the object before had left (rsx_dispatch.c, rsx_orec.inc.h).** A record was looked up by all the
registers, so an object drawn after a different neighbour was a new record. A stretch of commands is now found by where it
starts, then by the registers after it.

- PC, in the level's opening: 111,592 of 149,748 stretches met before, 105,426 of those by their start alone; none lost for
  room. The tables take about the memory of hw72's.
- The last sixteen fragment programs' places are kept, from one (s_fpls).

**Stale draws, found by the comparison. hw72 has them too.** An unchanged block is checked one line a frame, and the line
was picked by the frame's number, so data drawn every other frame never had half its lines looked at. Three fixes:

- or_turn picks the line, no longer the frame's number alone;
- a block's lines with texture units' words are looked at every frame;
- a block that draws without indices (the titles' strings) is read whole every frame; index and vertex runs up to 256 bytes are
  compared whole.

Old textures were drawn for up to 7 frames at the level's choice. That may be the text's single blink; not proven.

**Smaller:**

- Textures are given back oldest first and only down to a margin (F360_TEX_HOLD), not all at once. ~1 to 1.5 ms a frame.
- The job worker beside the sound engine leaves the last 12 jobs of a list to the others, from 4: its jobs took 0.4-0.8 ms
  in crowded views against ~0.18. Expected 1-2 ms a frame off t1's waits.

**Checked:**

- Replay against the ordinary walk (F360_OREC=2, PC, the staged code, from the title through the village, Cosmos and the
  level's choice into play): pc94v 653,591 stretches and pc95v 564,645, none different. The build before the last fixes had 71
  by the level's choice. pc95v also checks which record the start leads to (the way most draws take on the console; not
  compared before it): 502,087, all the right one.
- The replay in use (F360_OREC=1, PC): pc91r into play, right picture, no hang; pc93r as far as the level's opening. Both are
  from builds before the last changes.
- **Not run anywhere: the slower worker's 12 jobs as a speed change, the texture margin under real pressure, and the look of
  the corners and the rainbow.** The console decides all of them.

**For the console run:** "[orec] ... hw73: of those met", most by the start; "not taken" and "could not be kept" small; "the
least memory free" above ~10 MB; "[limits]" the walk, expected ~20-22 ms; the GPU, expected ~29. Off switches: F360_OREC=0,
F360_SPRITE_AVG=0, F360_TEX_HOLD, SPURS_JOB_SLOW_LEAVES=4.

**Next limit if those hold: the main thread, ~31-36 ms in crowded frames.** Game code ~24; image 4's 36-45 small jobs ~5; the
last chain (images 5, 8, 2, 7) ~4-7. Then three GPU passes of one draw at 1280x672, ~8 ms together, of which merging may save ~5.

**Line endings:** the deps' video files are LF; cellSpurs.c and these notes are CRLF. An edit script that wrote CRLF made two
patches 17,000 lines longer until they were put back.

Staged: E:\Apps\forever360\f360.xex (work/hw73/f360.xex, SHA-1 e987d19a4ea8019c73f1561273ed3312f45abe8e).

## 2026-12-30: hw72 staged (crowded views: the replay's tables, the game thread's job waits, a pass kept whole; the blue flower)

**The user's run of hw71:** previews, planets, beacons and the sparkle are right. Left: corrupt pixels as the large blue flower
opens and closes, "just like the sparkles used to", and very minor, transient thin black flecks near previews and the
results' planets (not worth work now, the user says). Faster; very slow with many objects in view; near 30 fps facing walls.

**hw71's numbers** (work/hw71/console/f360.log, survey2, 11 windows of 626-1,058 draws): 28.0 ms + 24.7 us x draws.

| draws | hw69 | hw71 |
|---|---|---|
| 800 | 63.1 ms (15.8 fps) | 47.7 ms (21.0) |
| 1,000 | 74.3 (13.5) | 52.6 (19.0) |
| 1,200 | 85.5 (11.7) | 57.6 (17.4), past the windows measured |

Frames of 400+ draws by vblanks, hw71 (hw69): 1 0% (0.1), 2 30.2% (7.0), 3 47.0% (31.5), 4 14.5% (38.1), 5+ 8.3% (23.5).
Limits, ms a frame over 30 level windows: the walk 45.9; t1's game code 23.6, flag waits 14.9, syscalls 11.0; jobs summed
9.5; backend worker 16.5; sound 21.6; GPU 28.9 at 1,007 draws.

**Why crowded views were slow: the replay's tables were full.** In the 600 flips to 8,400: 604,094 stretches, 263,310 replayed
at 27 us, 170,549 refused for want of a block, an ordinary one ~62 us. Records, blocks and arrays were all at their limit.

- **Tables (rsx_orec.inc.h):** 6,144 records (3,072), 6,144 blocks (2,048), 8,192 arrays (4,096), a 10 MB heap (6). Views,
  layouts and samplers are shared, and register deltas are kept inline with an overflow pool.
- **Fewer memory misses:** a record is 512 bytes on 128-byte lines, a block 128 with its words inline when short. The next
  record's dependents are prefetched; a lookup tries the entry that followed last time; an unchanged block is read one line a
  frame, not whole (whole when new, idle or marked volatile).
- **Draws that aren't indexed are kept too:** the interface's quads, ~30 a frame.

**The game thread's job waits (cellSpurs.c).** One 65.9 ms frame spent ~12 ms in ~25 rounds of one job each: t1 adds a job,
wakes the walker on another hardware thread, sleeps, is woken.

- A thread that waits on an event flag walks a short pending chain itself (SPURS_JC_TAKE=0: off); the walker isn't woken for
  runs that are waited for at once.
- A single job before a SYNC runs in the walk; native skinning lists run in parts of 6 (SPURS_NATIVE_PARTS=0: off).
- The worker beside the sound engine leaves a list's last 4 jobs to the others (SPURS_JOB_SLOW_LEAVES).

**A pass kept whole (rsx_vulkan_backend.c).** A new texture's first barrier and upload ended the open render pass, and the next
draw began it again, eDRAM stored and loaded back: 370-983 times in 600 flips in levels, about once a frame. They now go into a
command buffer of their own, submitted ahead of the batch: nothing recorded so far can name an image that didn't exist.
Freeing a texture submits the batch first, so its memory can't be one still in use. F360_VK_PRE=0: as before.

**The blue flower: a sprite shrunk far more than the star cluster.** 880 texels drawn from 25 pixels up as it opens and down to
42 as it closes, so a pixel covers up to ~1,200 texels and hw71's linear filter read 4 of them. A sprite's fragment program
now reads sixteen places over the pixel's own area, texel by texel, each colour weighted by its alpha
(rsx_fp_apply_sprite_average). A program whose averaged form isn't in the pack is drawn with its plain form.
F360_SPRITE_AVG=0: hw71's. The pack has the averaged forms: 529 programs, 600 containers.

**Checked:**

- Replay compared with the ordinary walk (F360_OREC=2, PC): pc86 366,499 stretches, pc88 1,318,683, no field different. **Both
  only in the Village Square, not in a level.** pc88 stopped short when the user chose to go straight to the console.
- pc87 (PC, in a level, replay and job changes on): 68,204 of 73,068 stretches met, 55,651 replayed, none refused for room;
  252 of 7,502 flag waits blocked (nearly all in hw71); no hang.
- **Compiled but never run anywhere: the pass change.** The flower's look waits for the console too.

**For the console run:** "[shader pack] 529 programs"; "[orec] tables:" with records under 6,144 and none refused for room; "the
chain walked by its waiter (hw72"; "new images made ahead of the open pass (hw72)" above 0, and L3969 near 0 in "passes begun
again". If textures come up wrong or late: F360_VK_PRE. If it hangs: SPURS_JC_TAKE.

**Next limits if the walk falls as hoped:** the GPU (28.9 ms at 1,007 draws; three passes of a single draw at 1280x672 cost
~5 ms of it) and t1's own code (~24 ms).

Staged: E:\Apps\forever360\f360.xex (work/hw72/f360.xex, SHA-1 69d3bcacf6eb227239c2bae33f1dc8e3fd46aaf6).

## 2026-12-30: hw71 staged (the missing previews and the spiral; every shader the game ships is in the pack)

**The missing previews: programs the console didn't have.** The console compiles no shaders: it draws with a pack made on
the PC, and a program not in it drew nothing. The pack held the 44 programs that PC runs had happened to draw. Every
console log since hw43 names the same two or three as missing; the notes had them down as refused by xost, which was wrong.

- F6CD63F5 (one light, a texture, alpha test GREATER) draws the picked-up object in the circle at the bottom left. Seen
  on the PC: the program is first made in the very frames that show a preview (pc80, flips 18609-18612), and the draws
  inside the preview's own depth clear (117,427 160x160) are the backdrop (75688166, in the pack), the object (65A7BCDA =
  F6CD63F5) and the label (D261FB5D, in the pack).
- 326B85E9 is its close relation (first missed late in a run, flip ~10,800 of hw69).
- 9EBBEF1F reads the pixel's 1/w for a texture projected on the screen; drawn in levels (a mesh of 190 vertices).
- Which of them draw the planet and the beacon isn't known; both default-material models, so they may well be fixed too.

**Fixed as a class, not program by program:**

- **tools/shader_library**: the game's shaders are Cg binaries lying uncompressed in kdp_ps3_os.DAT, 278 vertex and 278
  fragment. Each goes through the renderer's own decompiler and Xenos rewrite, fragments with no alpha test and with
  GREATER, GEQUAL and NOTEQUAL (the function comes from each model's material). 398 distinct texts. It reproduces the
  known ones exactly: all of the pack's 44 but the renderer's own 3, and all 19 the console ever missed.
- **1/w for Xenos** (rsx_hlsl_xenos.c): 20 programs read it, all to project tc2. A pipeline with one takes a vertex
  program that passes the clip w in the fog output's w, which nothing uses; other pipelines keep theirs.
- **The pack (work/make_pack_hw71.sh): 401 programs, 472 containers, xost refuses none.** The 44 old programs' containers
  are byte for byte the same (work/besweep/bundle_check.py). vulkan4xenon only hashes a module's words to find its
  container, so the SPIR-V (5 KB a program, twice) is replaced by six words that hold the key (make_shader_pack.py --stubs).
- **No more silence:** a draw without a program is counted, and the beat says "N draws LOST for want of a program".

**The spiral's bad pixels: point-sampled sprites.** Not a console fault: the PC draws the same. The game's interface is laid
out for 1920x1080 (its matrix is 1/960, 1/540), where a sprite's texel is a pixel, and asks for its 2D sprites point sampled.
At 1280x720 every sprite loses a third of its rows and columns, and one that shrinks breaks up: the 880x880 spiral at under
a third of its size, then its cluster of ten stars, 112 texels in 42 pixels, a scatter of loose pixels (the "smoke").
eng_decode_sampler now samples a sprite smoothly. Sprites alone have both filters nearest and clamp all three ways (13,600
binds of 7 runs: one fragment program, 75688166); models wrap, and the game's own scalable text already asks for linear.
F360_SPRITE_SMOOTH=0 as before.

**Ruled out on the way:** the Prince's draws scaled to nothing as the spiral closes (degenerate triangles, no pixels);
xSDK's mips of sizes that aren't powers of two (stored rounded up, right); vulkan4xenon's clear inside a pass (right).

**The draw list** (Back held 1 s on pad 1) also has the clears, each draw's viewport, and NO PROGRAM lines.

**For the console run:** "[shader pack] 401 programs; vulkan4xenon bundle 472 containers"; no "[shader pack] miss", no "draws
LOST". hw70's performance work is in this build too and hasn't run on the console: its lines are under hw70.

Staged: E:\Apps\forever360\f360.xex (work/hw71/f360.xex, SHA-1 92c4fe2c746decb22a8abc89054b28057dd698b2).

## 2026-12-30: hw70 staged (the push to 30 fps, round 2: native jobs on the walker, whole objects replayed, splats out of memory)

**Where hw69 stood (work/hw69/console/f360.log):** survey2's fit is 18.4 ms + 55.9 us x draws: 63.1 ms at 800 draws
(15.8 fps), 85.5 ms at 1,200 (11.7 fps). Level frames of 400 draws and more, by vblanks from flip to flip: 1 or less
0.1%, 2: 7.0%, 3: 31.5%, 4: 38.1%, 5 or more 23.5%. At 1,000-1,200 draws, ms a frame: walk 58-76; t1's game code 20-33,
its flag waits 20-41, its syscalls 14-27; jobs summed 21-31; the backend's worker 19-26; the GPU 28-30. Draw records
were worth +0.72 fps.

**vec_splat went through memory (the round's surprise).** The console's GCC 15 folds `vec_splat` into "take the lane as
a scalar, make a vector of it". Without direct moves between the register files that is stvx, lwz, stw, lvewx, vspltw:
two loads of what was just stored, ~40 cycles each on the Xenon. The program had 1,977 of them, in the sound engine's
hottest loops, images 2, 4, 5 and 8, and this round's own kernels. `__builtin_shuffle` by a constant stays one vspltw:
runtime/spu/spu_helpers_vmx.h (SPU_VSPLTB/H/W) and console/native/f360_vmx.h (F360_SPLATW). 135 are left, scalars that
really go to a vector register. work/vmx/splat_scan.py counts them in a disassembly; run it on every new VMX kernel.

**What t1 waited for** (work/waits.py on the [timeline] lines): in frames of 60 ms and more, 13.5 ms a frame on image
1's list, in one wait; 4.0 on image 4 (12 waits), 3.0 on image 5, 2.4 on image 9 (51 waits). Images 2 and 8: nothing.

**Built:**

- **Image 1, the skinning, as a whole native job** (console/native/f360_skin.h, f360_skin_job): runs on the thread that
  walks the chain, on guest memory in place: no local store, no copies, no worker woken. ~310 jobs a frame at ~90 us
  each before. F360_SKIN=0 off, F360_SKIN_CHECK=1 compares each job with the lifted one. PC, in a level: 259,358 jobs
  compared, 0 differ (worst 4.2e-7 of a job's largest value).
- **Image 5's object loop as one VMX kernel** (f360_cull.h, F360_CULL, F360_CULL_CHECK). PC: 7.6 million objects
  compared, 0 differ.
- **The game's own box test** (0x36A668, a box through a matrix; 0x36A4A0, that box against six planes), found by
  sampling t1 on the PC (tools/thread_sample.py reads the plain build's link map now): a third of t1's game code there,
  and nearly all store-then-load on the Xenon. rehost.c puts jumps to f360_box.h's kernels at both (F360_BOX=0 off).
  400,000 random boxes against the game's own machine code under qemu: 0 differ.
- **Whole objects replayed by the walk** (rsx_orec.inc.h, F360_OREC): an object whose commands are the last frame's is
  drawn from its record. Replays of 25,497 and 24,804 recorded draws: the same draws as the ordinary way.
- **Image 9 (the event-flag setter) done by the dispatcher itself** (SPURS_JOB_EFSET), ~51 waits a frame.
- **Job descriptors copied at dispatch**, and a chain's place kept, so a job never reads a descriptor the game has
  already refilled (images 5 and 8's HALT-ASSERTs). 0 halts in the PC level runs.
- **Short sleeps** (console/platform/short_sleep.c, F360_SHORT_SLEEP) and **vblanks by the clock** (F360_VBL_CLOCK).
- **On request, hold Back 1 s on pad 1:** four frames' draw lists and a picture (f360_draws_<flip>.txt,
  f360_cap_<flip>_surface.bmp) beside the XEX.

**For the console run:** `[limits]`, `[frames]`, "[jobprof] image 1 by the kernel" (us a job), "[jobprof] the game's own
box test" (boxes a 10 s), "[rehost] the game's box test: 2 of 2".

Staged: E:\Apps\forever360\f360.xex (work/hw70/f360.xex, SHA-1 c998977661bc681abcf5370590075f5dcd814c07).

## 2026-12-13: hw69 staged (the push to 30 fps, round 1: draw records; the frames' pace, the limits, one frame's timeline)

**No hw68 console log:** E:\Apps\forever360\f360.log is still hw67's (same SHA-1 as work/hw67/console/f360.log). hw68
never ran on the console, so this round starts from hw67's numbers. hw69 carries hw68's changes: halted jobs run
again, and the job chain's walker off the main thread's hardware thread.

**Where hw67 stands (~970 draws a frame, 14.7 fps):**

| Limit | Now | Needed for 30 fps |
|---|---|---|
| The walk (hardware thread 2) | 55.7 ms a frame: draws 35.7 (36.8 us each), outside them 20.0 | 25 ms or less |
| t1, the main thread | game code 20-31 ms, event flag waits 20-40, syscalls 3-20 | - |
| SPU jobs, summed over the runners | 35-72 ms; image 1 is 30-50% of it | 25 ms or less |
| GPU | ~30 ms a present | 25 ms or less |
| The backend's worker | ~21 ms busy | - |
| The sound engine | 3.3-6.5 s of work in 10 s | 3 s or less |

survey2's fit for hw67: frame = 20.5 ms + 49.5 us x draws, so 60.1 ms at 800 draws (16.6 fps) and 79.9 ms at
1,200 (12.5 fps).

**A1, draw records (rsx_draw_engine.c, rsx_dispatch.c):**

- The walk's profile is flat: the largest single part is under 7%. Most of a draw's setup decodes the same state as
  the last time the same object was drawn: its vertex layout and streams, the render state, the pipeline, and the
  texture binds.
- The dispatcher now keeps a 64-bit hash of every 3D register (`all_vhash`), updated as registers are written. Left
  out: registers that change every draw without changing its setup (vertex constants, transform data, labels,
  semaphores, the index range, the draw calls themselves). F360_DREC_NOKEY="lo-hi,..." adds more.
- A draw's key: that hash, the vertex program's hash, the fragment program found by the fast path, the primitive, the
  tiling generation, the index count and each batch's range.
- A record keyed by it holds the layout, the native streams (taken only when the index run's range matches), the
  render state, the pipeline (taken only when the targets match), and the texture binds. Texture binds are taken
  only when each texture handle is unchanged, checked this frame and not rewritten.
- Constants, the backend's binds and the draw itself still run every time.
- Records are not kept for draws that are converted, use the built-in programs, or have a stream in the per-draw
  constant copy or a detiled copy.
- A table of 2,048 sets of 2 ways, ~1-2 MB, least recently used goes.
- F360_DREC=0 off, 1 on (the default), 2 verify (every field compared with what the draw built itself, plus a check of
  the register hash against a full recompute every 512th compare). A/B mode 2 is now "the draw records off". hw68's
  chain walker stays off hardware thread 1 in every mode.
- The expected saving is 9-13% of the walk's samples, ~6-9 ms a frame at 1,000 draws. That's an estimate only: PC
  timings don't carry over.

**Measuring (cellGcmSys.c, f360_tl.h):**

- `[frames]` every 10 s: flips, draws a frame, and how many vblanks each frame took: 1, 2 (30 fps), 3 (20), 4 (15),
  5 or more. This is the 30 fps goal's measure.
- `[limits]` every 10 s: ms a frame for each limit, from the values the other reports last gave:
  - the walk busy, with draws and outside them from the 600-flip report;
  - t1's game code, its event flag waits (the import 0x373523D4) and its syscalls;
  - the jobs summed over the runners;
  - the backend's worker, without its spin;
  - the sound engine.
- `[timeline]`: every 300th frame (F360_TL=<frames>, 0 off), one frame's events, printed with the next `[frames]`
  line. Events: flips; every 100th draw; labels the walk writes; t1's flag waits and the job image that let each one
  go; job runs by runner, merged per image; the backend's submits and presents.
- The backend's spin before it sleeps now has its own `[where]` tag ("its spin for more"), so it no longer counts as
  recording.

**PC checks (tutorial, work/pc43flips.ps1, hidden and muted):**

- pc69a (F360_DREC=2): 1.1 million compares; 0 differ in layout, streams, render state, pipeline or textures; register
  hash drift 0 of 2,153 checks. 87% of eligible draws found a record. ~11% of draws can't keep one because a stream is
  the per-draw constant copy.
- pc69b (F360_DREC=1): records taken for streams, render state and pipeline on every hit, and for textures on 95% of
  hits.
- pc69c (on) and pc69d (off), same flips: the captured frames match apart from 50-300 pixels on the animated
  katamari.
- The PC runs at the game's pace: 100% of frames at 2 vblanks.
- The timeline shows the main thread waiting on flags 0x...2400 and 0x...2500 about 20 times in a row, each released
  by one image 4 or 9 job on one runner. That's a serial hand-off chain to measure on the console (B3).

**For the console run:** the `[frames]` histogram, `[limits]`, `[timeline]`, and the "draw records (hw69)" lines.
Check: the found share near 87% in the level, verify not run (mode 1), and the walk's ms a draw against hw67's 36.8 us.

Staged: E:\Apps\forever360\f360.xex (work/hw69/f360.xex, SHA-1 1712dc23addfee4e7c75021fd8726e9c361da26e).

## 2026-12-13: hw68 staged (the performance review; halted jobs run again; the job chain's walker off the main thread's hardware thread)

**hw67's console run (work/hw67/console/f360.log):**

- The freeze at ~460 s: `[spu] HALT-ASSERT heqi pc=0x014D0 img=8`, a job of image 8 (kfjob_0055FA00) stopped on its own
  DMA-argument check (address not 16-byte aligned, or a tag over 31). Its work never happened, nothing set the event
  flag 0x11B12500, and the main thread waited on it forever (`EventFlagWait BLOCKED`). The guide button still worked:
  the system was alive, only the game was waiting.
- The disappearing objects: image 5 (the object job, ~126 objects a job) stopped on the same kind of check 27 times
  in hw67, at 0x12E4, 0x134C and 0x15C4. Each stop dropped that job's objects for a frame. By build: hw50-hw59 0,
  hw61 3, hw62 9, hw63 0, hw64 2, hw65 17, hw67 27. None before hw60, which moved the chain to a thread of its own.
  More objects on screen, more jobs, more stops: the user's "a ton of them as I got a lot bigger".
- hw67's mip cap did not change the heart beacon, the Cosmos title or the spiral. The mip-tail idea is refuted.

**The review: every performance round, at the same load**

Runs went to different levels, so builds are compared at the same draws per frame. Each build's 10 s windows with
500+ draws a frame are fitted as frame time = a + b x draws, read at 800 draws (work/survey2.py):

| Builds | ms a frame at 800 draws | fps |
|---|---|---|
| hw44-hw53 | 77.8-80.3 | 12.5-12.9 |
| hw54-hw56b | 86-115 | 8.7-11.6 (regressions) |
| hw58 | 66.1 | 15.1 |
| hw59-hw62 | 62.3-65.0 | 15.4-16.1 |
| hw65 | 58.3 | 17.1 |
| hw67 | 60.1 | 16.6 |

- One real step since hw44: hw58, native job code and the SPU DMA engines kept across jobs (-12 ms).
- hw59-hw67, nine rounds, took about 4-6 ms more. The walk's cost per draw fell from 43 to 36 us in those rounds,
  but the frame barely moved.

**Why:**

- The frame has two limits of about the same size. Cutting either one alone barely moves it.
  - The main thread runs the game's own code ~45% of the time (~27 ms a frame since hw58). It waits 40-53% in
    cellSpursEventFlagWait (its beat lines: the import called from 0x3D66A4) for SPU job results.
    27 ms + ~24 ms of waits + ~6 ms of sleeps is the ~60 ms frame.
  - The walk is ~86% busy (~50 ms of work a frame), alongside.
  - hw64's A/B showed the same from the other side: image 5 at 2.4x the speed gave 1-2 fps.
- The time report never named those waits: its 40-slot import table was full before the level, so the
  biggest import got no slot. It's 128 slots now.
- The PC run with the new account (pc68b): about 6 waits a frame on flag 0x11B12500. Each ends right after an image
  9 job, and only the chain walker runs image 9 jobs.
  - The walker has been on hardware thread 1, the main thread's, at a lower priority (hw60).
  - A frame's jobs could only start once the main thread stopped to wait for them, so game code and the job chain ran
    one after the other.
  - hw59's and hw61's A/Bs moved threads within hardware thread 1 (worker out, walker on the main thread or beside
    it): no difference, as this predicts.
- Job work in a level window: ~53 ms a frame summed over the runners. Image 1 (skinning, native since hw57) is 25 ms
  of it, image 5 9 ms, image 8 5.5 ms, image 2 4.8 ms.
- Total CPU at 16.5 fps: walk ~50 ms, backend ~38 ms (64% busy), jobs ~53 ms, game code ~27 ms, and the sound engine
  half a hardware thread. That's ~3.5 of the 6 hardware threads. At 30 fps it would need more than the machine has,
  so moving work around can't get there: the total has to come down.

**The course from here:**

1. **The job chain off the main thread's critical path (hw68, below):** the walker on its own hardware thread, so
   jobs run while the game code runs. Then, with hw68's flag account in hand, the chain's serial parts.
2. **Retained draws (next):** 1,480 of 1,633 called blocks are byte-identical frame to frame. A repeated object
   should cost a lookup and its new constants, not a full translation: no decode of its vertex-setup and draw blocks,
   no fetch plan, references, pipeline or descriptor work. The heap's write tracking is in place for it (64 KB
   pages made inaccessible: hw67's self-test passed on the console). Target: the walk's plus the backend's ~95 us a
   draw down to ~30.
3. **Hardware thread 3:** idle until now; the walker takes part of it in hw68. A second walk thread for the draw
   half is the step after the retained draws.
4. **No more per-part trims of the walk:** they've stopped paying.

**hw68:**

- **A job that stops on its own assertion is run again** (spurs_job.c spu_run_spurs_job): up to three times, from its
  descriptor, outputs written over.
  - If the bad arguments came from a timing race, the next run reads settled data and the objects draw (and the flag
    gets set: no freeze).
  - "[spurs-job] img=N: a job's assertion (hw68), gone/still there after K more runs" lines count both cases. The
    first six dump the descriptor's words.
  - SPURS_JOB_RERUN=0: as before.
- **The job chain's walker on hardware thread 3** (rehost_xsdk.c f360_chain_hw). The A/B's mode 2 puts it back on 1,
  as hw60-hw67, in 10 s turns (the walker moves itself at each walk). F360_JC_HW=<n> picks one; F360_JC_AB=0 stops
  the A/B.
- **The main thread's flag waits accounted** (cellSpurs.c ef_account). Every 10 s, per flag: waits, how many blocked,
  the time blocked, and which job image finished last before each wake. Lines: "[ef] flag 0x... these 10 s (hw68)".
- **The fragment program's constants kept with its shadow** (rsx_draw_engine.c eng_fp_fast):
  - hw67's console: finding the program and collecting its constants was still 1.43 s a 600 flips (2.6 us a draw).
    The slot compare and the conversion were the cost, not the guest reads.
  - While only constant slots changed (the per-draw NV308A patch), only those constants are converted again; the
    rest is copied.
  - One use in 64 is checked against the full compare, and any difference is counted.
  - PC tutorial (pc68a/pc68b): 234,900 and 51,010 uses, 0 different.
- The import table: 128 slots a thread (rehost.h RH_PROF_NIDS).

Staged: work/hw68/f360.xex, SHA-1 a1c9c11b5ffc00918eb0a38aaf5889a6e1ccf66b.

**For the console log:**

1. The "[ef] flag" lines: the main thread's waits by flag and by the job image that ended them.
2. The A/B paired line: the chain walker on 3 (as built) against 1.
3. "[spurs-job] ... a job's assertion (hw68)" lines: whether runs again finish (a race) or not (the code).
4. The "[time] t1" lines now name the flag-wait import with its share.
5. Whether objects still disappear, and whether the freeze comes back.

## 2026-12-11: hw67 staged (how the game submits its draws; fragment program shadows; no packed-tail mips on the console)

The user asked why perf ideas keep needing console runs, and whether testing only the tutorial on PC was part of it.
They asked for the visual backlog to be worked now, and for a renderer rewrite like the sound engine's.

**Why PC predictions miss:** the console's walk time is guest-memory misses taken one after another (~316 ns each,
in-order cores). The PC's out-of-order cores and big caches hide them. The PC route only reached the tutorial
(~250 draws, a small katamari). PC runs can now load a copy of the user's save (commit 4e56370: capture on request,
full-size and burst captures, sticks by pad file).

**How Katamari Forever submits its draws** (F360_FIFO_TRACE=<flip>, a header trace, PC tutorial, flip 2200):

- 53,414 headers a flip, 1,665 CALLs into command blocks in main memory (IO 0x08Dxxxxx).
- Each object:
  - a CALL into a vertex-setup block: 16 attribute formats and 16 offsets, one header a word, then 0x1C30;
  - a CALL into a draw block: index array, begin, two DRAW_INDEX_ARRAY batches, end;
  - inline in the ring: the texture registers, two transform-constant uploads, and a 4-word NV308A transfer that
    patches one constant into the fragment program in local memory.
- 1,480 of the flip's 1,633 called blocks are byte-identical in the next flip: per-mesh blocks built once.
- The game's draw code is two small libgcm-style routine groups (0x3F85C0-0x3F8DDC, 0x3FAF00-0x3FB490). Intercepting
  them would save the decode outside draws (~19 ms a frame on the console). The draw work itself (~35 ms) would remain.

**The walk's cost, by part (hw65 console, per 600 flips):**

| Part | Time | Per frame |
|---|---|---|
| Vertex fetch: fragment program read and its constants collected | 1.55 s | 2.6 ms |
| Vertex fetch: plan preparation and native binding | 2.44 s | 4.1 ms |
| Vertex fetch: index references (kept runs, sampled) | 1.60 s | 2.7 ms |
| Textures | 4.2 s | 7.0 ms |
| The per-draw fragment constant patch (0x0300/0304/030C/0400) | ~1.75 s | 2.9 ms |
| The vertex-setup block (0x1740 runs) | 2.1 s | 3.5 ms |
| Transform constants (0x1EFC) | 2.3 s | 3.9 ms |

No single big item, as the sound engine was. It's a sum of ~15 parts of 1-10 ms each, mostly misses. Reaching
30 fps needs the per-draw cuts and a second thread for the draw half of the walk. That split must handle the
per-draw fragment program patch: the walk writes it into guest memory, and a draw thread reading later would see a
later value. The shadows below are the first piece of that.

**hw67:**

- **Fragment program shadows** (rsx_draw_engine.c, eng_fp_shadow, rsx_fp_shadow_note):
  - Each program is copied to host memory at its first use in a frame.
  - The walk's own writes keep the copy current: inline NV308A words, both paths.
  - A write the walk doesn't make drops every copy: gcm_store, SPU PUTs, the kernel's (rsx_wt_unprotect_range).
  - The slot compare reads the copy, not guest memory. One use in 32 is compared with guest memory and a difference
    counted.
  - Basis: a PS3 title can only change a program the GPU may be reading through the command stream, in order with its
    draws.
  - PC tutorial: 236,700 of 237,900 finds from a copy, 6,900 compared and 0 different.
  - F360_FP_SHADOW=0 turns it off; A/B mode 2 also turns it off.
- **No mip level in the packed tail on the console** (rsx_vulkan_backend.c, vk_eng_texture_create, Xenos mode):
  - Mip chains stop at the last level over 16 texels on a side.
  - Every console-only item on the user's list is drawn small: the heart beacon black from afar, the Cosmos titles'
    flicker, the spiral's sparkles.
  - The PC draws the spiral (bursts every 3 flips) and the King's Cosmos title (12 frames) right.
  - This is a test of the mip tail and a fix if it is the cause. F360_MIP_TAIL=1 keeps every level.
- **Console self-test of a 64 KB page made inaccessible:** the game's heap (meshes, index runs) is in 64 KB pages.
  Tracking it would remove the sampled index checks and allow keeping static vertex streams on the GPU.
- **F360_FIFO_TRACE=<flip>:** every header the walk reads in that flip and the next. Counted by flip words; the
  title's flips are lv1 words, not cellGcm calls.

**For the console log:**

- hw66 never ran on the console: the USB log was still hw65's. hw67 carries hw66's counters: sampled index runs found
  changed despite unchanged samples (the disappearing-objects suspect), program runs, draw bursts.
- The "[wt] self-test, a 64 KB page made inaccessible (hw67)" line.
- The "fragment program shadows (hw67)" line: stale count and finds.
- The beacon, the Cosmos titles and the spiral with the mip cap.

**PC findings:** music decode errors (ATRAC) on PC only (0 on the console); the PC tutorial hung once at ~6,000 flips
(pc66y). The storybook map runs ~62 frames a second on PC.

## 2026-12-11: hw66 staged (vertex-program uploads in one call, each draw's guest lines asked for at once)

The user, with hw65's log: objects have been briefly disappearing or flickering for the past few builds, more as the
katamari grows. Make this round mainly about performance.

**What hw65 showed (work/hw65/console/f360.log, ~380 s, no freeze):**

- **The touch-ahead did nothing:** paired -0.03 frames a second (+- 0.39, 28 turns). Image 5 per object: 4.2-4.9 us
  with it (the touch ~140 us of a ~590 us job), 3.9-4.7 without. Its cost isn't memory. Off by default now
  (F360_L5_TOUCH=1 turns it on).
- **Levels:** 13-17 frames a second a turn, 850-1,230 draws a frame.
- **The walk is the cap:**
  - 78% of the time over 600 flips (32.5 of 41.5 s), ~54 ms of a ~69 ms frame. Asleep 13-22% of its samples.
  - Draws 21.3 s (35 us a draw): vertex fetch 6.2, textures 4.2, the backend's draw 4.3, program and pipeline 1.8,
    the rest 3.5.
  - Outside draws 11.2 s: ~106,000 methods a frame at 0.18 us.
- **The main thread:** imports 47% (the job chain's waits), syscalls 20%, game code 33%. Image 5 jobs come one at a
  time. Yet image 5 at 2.4x the speed (hw64's A/B) gave only 1-2 frames a second: the walk caps the frame first.
- **The GPU:** 27.8 ms a present.
- **Where a draw's walk time goes:** misses on guest lines read one after another (~316 ns each on the console).
  - The fragment program: ~669 bytes, "program inputs" ~2.5 us a draw.
  - A kept index run's six sampled words and its table set: "the index scan", ~2.2 us a draw.
- **Vertex-program uploads:** about 1,700 words a frame (0x0B80-0x0BFC), over half the 3D words taken one at a time
  through rsx_dispatch_method.

**The disappearing objects:** not found yet.

- Checked:
  - hw63's fetch plans. A kept plan's only address fields (base_offset, each attribute's offset and location) are
    patched from the registers at every draw (rsx_vertex_fetch_plan_head, rsx_dsp_get_vertex_attr), so nothing else
    in it depends on them.
  - hw64's parts difference. It came from the parts reading every object at the job's start; parts have been off
    since.
- Candidate: hw60's kept index runs outside the write tracking (every main-memory index buffer). Each is checked by
  six sampled words and read in full every 32nd use. A buffer rewritten in place with those six words unchanged would
  draw with the old indices for up to 31 draws.
  - hw66 counts these at the full read. Line "[rsx engine] flips N: sampled index runs read again in full with their
    sampled words unchanged X, found changed all the same Y".
  - PC: 7,326 rechecks, 0 changed. F360_IXC_SAMPLED=0 turns the kept runs off.

**In hw66:**

- **Vertex-program upload runs in one call** (rsx_dispatch_prog_run, rsx_draw_engine_prog_run, cellGcmSys.c):
  - Stores as before: the register, its seen bit, each changed program word (its hash part, vp_serial).
  - The load pointer advances after each fourth lane.
  - PC: 621,128 words in 24,857 runs a 600 flips; the window gone from the word-by-word list.
- **Each draw's first guest lines asked for at once** (eng_draw_burst, at sink_end_body's start):
  - The fragment program's lines, up to the size of the draw before's program (256-1,024 bytes).
  - The index run's six sampled words and its table set.
  - Prefetches only (nothing read; a prefetch of an inaccessible page is dropped). PC: ~13.6 lines a draw.
- F360_HW66_OFF: 1 program runs off, 2 bursts off.
- **The A/B's mode 2:** the walk without hw66's cuts, paired.
- The recheck count above.

**What to look for in hw66's log:**

1. The paired A/B line (hw66's cuts against without).
2. The walk's share and its parts ("the FIFO walk", "program inputs", "the index scan", "word by word").
3. The recheck line's "found changed all the same" count, during the stretches where objects flicker.

**Staged:** E:\Apps\forever360\f360.xex (work/hw66/f360.xex, SHA-1 8dbae55a98738b2c50269ca068d6fc16762627eb). PC check pc66a (F360_WT_NOACCESS=1): frames correct, no faults, the counts above.

## 2026-12-11: hw65 staged (hw64's freeze removed; image 5's objects touched ahead and timed)

The user, with hw64's log: it froze during play (audio on, the guide button worked), so the run is short. Then: besides
the fixes, go all out on frame rate this round.

**What hw64 showed (work/hw64/console/f360.log):**

- **The sampled verify answered:** image 5 in parts differs from the lifted loop in 186 of 186 jobs, one at a time in 0
  of 186.
  - In parts, the differences are three quadwords just above sp (0x048A0): the slots the loop leaves for the code after
    it, the last object's distance and its box. Every job shows the same native value, with w = 0 where the lifted
    loop's w is -1. So the parts saw the last object's matrix as zeros: they read every object at the job's start, while
    the loop reaches the last one ~0.6 ms later.
  - That reads as a race with whatever fills those matrices, hidden by the loop's pace. Parts stay off; not fixable
    safely as they are.
  - The one-at-a-time native loop (hw59 on) matches the lifted one.
- **The A/B (the loop lifted as hw58 against native):** lifted 1.68 ms a job against native 0.70. Paired, native +1.0
  to +2.2 frames a second. Native stays.
- **The freeze:** at ~140 s, the main thread waited on flag 0x11B12500 for good. Image 5's job samples in the last 10 s
  were 99.5% at 0x0A40, one worker's whole time: a job spinning, not hw60's race. hw62 and hw63 had no such hang; hw64
  added the sampled verify. The verify restores the registers and the local store between its runs, not the MFC's queue
  and channels, and a job left waiting on DMA that never comes would spin. So the verify is off by default now
  (F360_L5_VERIFY=<n> turns it on).
- **The storybook map:** 425 presents in a 10 s (42.5 a second) early in the run, hw55's rate again (hw59-62: 33-37).
  The likeliest cause is the backend's worker on hardware thread 4 (its default since hw64).
- **Levels:** 14-24 frames a second a turn before the freeze (hw62: 12-26, mostly 14-16).
- **The main thread in play:** imports 50.9% (the job chain's hidden waits), game code 45.5%. Image 5 is the biggest
  job it waits on: ~35 a frame at 0.70 ms, ~24 ms a frame.

**In hw65:**

- **The sampled verify off** (hw64's freeze).
- **Image 5's objects touched ahead** (f360_native_jobs.c l5_touch):
  - Image 5's loop costs ~4.6 us an object on the console. Its arithmetic (~300 VMX operations, all inline) should take
    well under 1 us, so the rest is likely memory: each object's box (32 B) and matrix (64 B) lie at scattered guest
    addresses on 4 KB pages, and the loop's one-object-ahead prefetch is dropped on a TLB miss.
  - Before the loop, every remaining object's lines are loaded two objects (eight loads) at a time, all issued before
    any is used, so their misses overlap.
  - Results can't change: the loop still reads each object when it reaches it. Uncommitted pages are skipped. The list
    entries are read as bytes (no vector-to-integer move).
  - F360_L5_TOUCH=0 turns it off.
- **Image 5's loop timed:** a new line, "[spuprof] image 5's object loop timed (hw65)", gives jobs, objects a job, us a
  job (the touch's share) and us an object, with and without the touch.
- **The A/B's mode 2: image 5 without the touch-ahead** (as hw64), paired.
- The fetch plan's "draw before" memo is cleared while the table runs (a stale-memo hazard if the two paths alternate).

**What to look for in hw65's log:**

1. No freeze.
2. The image 5 timing line: us an object with and without the touch.
3. The A/B paired line.
4. The main thread's import share (hw64: 50.9%).

**Staged:** E:\Apps\forever360\f360.xex (work/hw65/f360.xex, SHA-1 ea938a27519fa705249665aa966b6b38747a546e). PC checks: pc65a (the hw61 plan path, F360_HW62_OFF=4: frames correct), pc65v (verify mode with the touch-ahead: 16,384+ loops, 0 differ).

## 2026-12-11: hw64 staged (image 5 under suspicion: its split off, a sampled verify on the console, an A/B against the lifted loop)

The user, with hw63's log: a regression, performance terrible. For the last few builds, walking on the storybook map has
been slow and choppy where it was smooth and fast. Standing visual issues, set aside until performance is better:

- the "King's Cosmos" / "RoboKing's Cosmos" text on the storybook map flickers constantly;
- the object previews at the bottom left in play are missing;
- the heart power-up's purple beacon looks black from a distance;
- the planet is missing while the King judges the level's result;
- the spiral closing in when a file is chosen shows corrupted pixels at its close.

**What hw63 showed (work/hw63/console/f360.log):**

- Levels at 3.7-4.5 frames a second, with ~4,800 draws a frame (hw62: ~960). Image 5 in parts ran (954 jobs a 10 s,
  534 parts taken by other workers, 650 calls refused while another job's parts were out).
- Image 5 ran ~35 jobs a frame, as in hw62, but image 4's jobs a frame doubled, and the game sent five times the draws.
  Image 5 is the visibility and distance test (each object's box against the view's planes); its results decide what
  the game draws. Either the split gives different answers on the console, or the play was in a much heavier place.
  The log alone can't tell which.
- The A/B paired (its first run): the backend's worker on hardware thread 4 +1.37 frames a second (+-0.71, 10 turns).
  hw62's pairing gave ~+2.
- **The storybook map** (a 60-frames-a-second scene; the menus are the game's own 30): 40-44 presents a second in
  hw43-hw55, 38 in hw58, 33-34 in hw59 and hw61, 37 in hw62. hw59 made image 5's object loop native.
- So both slowdowns line up with image 5's native code: hw59's loop (the map) and hw63's split (the levels).
  - PC checks found the native loop the same as the lifted one (pc62v, 16,384+ loops). They ran the tutorial on a
    little-endian host with exact floats; the console is big-endian with approximate floats.

**In hw64:**

- **Image 5 in parts off by default** (F360_L5_PARTS=1 turns it on).
- **A sampled verify on the console** (F360_L5_VERIFY, 64; 0 none):
  - One job in 64 runs the native loop and then the lifted one from the same state, and compares the local store and
    the live registers (img5_loop_verify, as F360_NATIVE_JOBS=2 does for every job). It alternates between the loop
    in parts and one object at a time.
  - New line: "[spuprof] image 5's object loop checked against the lifted loop (hw64 ...)", with jobs and differences
    for each way since the start. The first 12 differences are logged as "[native] image 5 object loop (0x14D8)
    differs: ..." with the first differing local-store address and both values.
  - The verify's stop and reference marks now work outside F360_NATIVE_JOBS=2 (thread-local, set only while a verify
    runs).
- **The A/B's mode 2: image 5's object loop lifted** (as hw58 ran it), in 10 s turns against native. In the paired
  line, a jump in draws a frame between neighbouring turns would show the native loop changing what the game draws.
- **The backend's worker on hardware thread 4 by default** (two paired A/Bs: +2, +1.4). F360_BE_HW=3 puts it back.
- PC (pc64a, F360_L5_VERIFY=8, the A/B on): 2,048+ sampled verifies, both ways, 0 differ; no faults.

**What to look for in hw64's log:**

1. The verify line, and any "differs" lines (the address says which output differs: the distance word, or the two
   plane bytes of a record).
2. The A/B paired line: frames a second and the draws a frame's drift.
3. On the storybook map: presents a second, against hw55's 42.

**Staged:** E:\Apps\forever360\f360.xex (work/hw64/f360.xex, SHA-1 192c0e876d99642a8536daf20b94c9e6127fd107).

## 2026-12-10: hw63 staged (image 5 in parts really on; fetch plans keyed without addresses; the A/B paired turn by turn)

The user, with hw62's log: is a 10 s A/B fair when the level's load moves? Some heavy stretches felt faster.

**What hw62 showed (work/hw62/console/f360.log):**

- **Image 5 in parts never ran on the console.** All 91 reports say 0 jobs. img5_loop_parts refused on `!vm_base`: the
  console maps guest memory 1:1 (vm_base is 0). On PC it is a real pointer, so pc62v/pc62w took the path. Image 5 still
  cost 0.62-0.66 ms a job, 85% of its samples in the object loop.
- **The A/B, as the user suspected:** the running totals by mode said as built 19.7 frames a second against the
  backend's worker on hardware thread 4 at 18.1. They mostly say which mode drew the heavy stretches.
  - Each turn set against the mean of the turns either side (the same stretch of play, about): worker on hardware thread
    4 +1.1 a turn (18 turns, +-0.5), as built -0.9 (19 turns, +-0.5). So the worker on hardware thread 4 is ~2 frames a
    second faster, about 3 standard errors.
  - The cost: image 5's jobs ran 0.66 ms there against 0.62 (hardware thread 4's job worker loses time to it).
- **Levels:** 12-26 a 10 s turn, mostly 14-16, as in hw61.
- **The walk:** 83% busy, ~58 ms a frame at ~960 draws.
  - Draws 23.6 s a 600 flips: vertex fetch 7.6 (the plan 3.6), the backend's draw 4.7, textures 4.1.
  - Outside draws 11.5 s: ~100,000 methods a frame at 0.19 us; only 13% of the words written are new values.
- **The fetch plan regressed:** "draw: fetch plan" took 5.0% of the walk (hw61: 2.0%). hw62's table hashed every draw
  and found 8,579 of 575,743, because each array's address was in its key and changes nearly every draw.
- **Texture binds taken again:** 260,937 a 600 flips (2.95 s, including the checks and uploads they led to).
- **Texture churn under the memory floor:** 1,040 released for memory a 600 flips (43 MB), 955 made again (0.67 s), and
  texture_create's queue drains 384 ms. That is the console's <40 MB free rule, not something to fix in the walk.
- **The main thread:** imports 44% (the job chain's hidden waits), game code 30%, the render wait 13%.

**In hw63:**

- **Image 5 in parts, on for the console:** the vm_base test removed (the sequential loop already reads vm_base + ea
  the same way). PC: "the first job, 128 objects in 8 parts", as before.
- **Fetch plans keyed by formats, defaults, divider and layout only** (dc_plan_get, dc_plan_addrs):
  - On a find, the plan's address fields are patched in from the registers: base_offset (0x1738) and each attribute's
    desc.offset and desc.location (0x1680 + 4a). These are its only fields set from them (rsx_vertex_fetch_plan_head,
    rsx_dsp_get_vertex_attr).
  - PC: every draw found its plan (set up 0-5 a 600 flips; before, most of them).
  - F360_HW62_OFF 4 still gives the draw before's alone.
- **The A/B, paired:**
  - Each 10 s turn's frames a second and draws a frame are kept (spu_workload.c s_ab_turn, rsx_draw_engine_draws).
  - New lines: "[spuprof] the A/B paired (hw63)" gives each turn against the turns either side: the effect, its +-, the
    turns used (play only, 300+ draws a frame), and the draws a frame's own drift meanwhile (near 0 when the pairing
    holds).
  - "[spuprof] the A/B's last turns" lists the last 8 turns as mode fps/draws.
  - Still as built against the backend's worker on hardware thread 4, now with image 5's parts competing for hardware
    thread 4's job worker.

**What to look for in hw63's log:**

1. The image 5 parts line: jobs, parts other workers took. Also t1's import share (hw62: 44%) and image 5's ms a job.
2. The A/B paired line.
3. "draw: fetch plan" in the walk's profile (hw62: 5.0%) and "set up" in the plans line.

**Staged:** E:\Apps\forever360\f360.xex (work/hw63/f360.xex, SHA-1 e15cb1c601969e2ded2e73c3bc8e07702f7a5e2f). PC checks: pc63a, pc63b (image 5 in parts, plans set up 0-5 a 600 flips, frames correct; both runs ended in the known paused-tutorial route variant).

## 2026-12-10: hw62 staged (image 5's object loop shared across the job workers; the walk's draws cut; the backend's worker placement A/B)

The user, with hw61's log: improve the code seriously so nothing keeps the game from a locked 30.

**What hw61 showed (work/hw61/console/f360.log):**

- Menus ~31 frames a second; the levels 11-23 a 10 s, mostly 13-16. The A/B's turns (the chain walked on its own
  thread against on the main thread) were alike: ~14-16 each in the busy stretches. No hangs: the walker race fix held.
- The GPU: 26.5-27.5 ms a present (hw59: 33-41). The 672 rows and hw60-61's pass fixes took ~7-10 ms off. Not the
  limit now.
- **The renderer's walk is one limit.** In the busy stretches, ~85% busy: 35.9 s of 42.1 s a 600 flips, ~60 ms a frame
  at ~960 draws. Its draws were 23.4 s (40 us a draw), and the rest 12.5 s (21 ms a frame).
- The walk's sampled profile (the run's end):

  | Part | Share |
  |---|---|
  | asleep | 20.7% |
  | binds queued | 9.6% |
  | plain runs, one after another | 7.5% |
  | texture binds | 5.4% |
  | program inputs | 4.7% |
  | constant runs | 3.9% |
  | header decode | 3.5% |
  | references (index scan) | 3.5% |
  | word by word | 3.3% |
  | vertices | 3.0% |
  | constants | 3.0% |
  | pipeline | 2.9% |
  | state | 2.7% |
  | fetch plan (native streams) | 2.6% |

- The backend's worker shares the walk's core (hardware threads 2 and 3). It was ~38% busy, so the walk lost issue slots
  and L1 to it.
- **The main thread is the other limit.** In the walker's turns, ~68 ms a frame: game code ~42% (~28 ms), a hidden
  import wait ~29% (~19 ms, the job chain's flag), the render wait (sc 92) 18.6%, pacing 7.6%.
- **Image 5 is most of that wait.** cellSpurs.c says the game sends image 5 as single jobs the main thread waits on.
  hw61: ~30 jobs a frame at 0.4-0.8 ms each (110-130 objects, ~4 us an object) while the other workers slept.
  Even with no renderer cost, the main thread stood at ~47 ms (~21 frames a second).

**In hw62:**

- **Image 5's object loop in parts** (f360_native_jobs.c img5_loop_parts, cellSpurs.c spurs_parallel_for):
  - The job's objects are taken 16 at a time (L5_PART) by its own runner and by the pool's idle workers. The pool
    worker loop takes a part before an open list's job or a queued job; the runner takes parts too and waits for the
    rest.
  - Each object is the same arithmetic as before on its own box and matrix. They are read from guest memory where the
    loop would have copied them into its double buffer; object 0's comes from the half the setup filled. Each object
    writes only its own record.
  - The local-store writes that outlast the loop are made once at the end, as the loop leaves them: the halves (the
    last two objects' box and matrix), r101's slot, r88's box, and the MFC's registers as the last GET set them.
  - It is taken only when every GET would take the lean path, the records are 16-byte aligned, and the records lie
    clear of the lists, halves, point and slots. Otherwise the loop runs as before. One job's parts are out at a time;
    a second job meanwhile runs alone.
  - F360_L5_PARTS=0 turns it off.
  - PC verify mode (F360_NATIVE_JOBS=2, pc62v) checked 16,384+ loops against the lifted code: 0 differ.
  - New report line: "[spuprof] image 5's object loop in parts (hw62)". It gives jobs, objects, parts shared, parts
    other workers took, and calls refused.
- **Texture binds taken again across frames** (rsx_draw_engine.c sink_bind_textures, s_ua):
  - The unit's plain-path decode is kept in a 512 x 2 table by its registers, for as long as no colour or depth target
    has moved (s_surf_gen).
  - A frame's first bind of a texture now runs only eng_texture_slot with the kept decode: the cache lookup and its
    once-a-frame check. Before, it ran the whole way: unit and sampler decodes, colour and depth target scans, the
    lookup.
  - PC: ~20,000-27,000 binds a 600 flips taken this way.
  - F360_HW62_OFF 1 turns it off.
- **Kept index tables read where they are kept** (dc_fused_index_cached, dc_o2u): no per-draw copy of the occurrence
  table (~450 bytes a draw). F360_HW62_OFF 2 turns it off.
- **Sixteen fetch plans kept** (dc_plan_get): the plan set up for a layout and its registers is copied back when they
  return. Before, only the draw before's was kept: 21% of the level's draws. F360_HW62_OFF 4 turns it off.
- **The draw census off** (F360_CENSUS=16 turns it back on). It hashed every draw's vertex and index bytes (~1.7 MB)
  on the walk each 16th frame, a question answered in hw47.
- **The A/B's mode 2: the backend's worker on hardware thread 4** (rehost_main.c be_idle_poll, rsx_be_thread.c
  g_rsx_be_idle_hook):
  - In 10 s turns with "as built" (hardware thread 3, beside the walk), so the walk's core is the walk's alone in
    mode 2.
  - The worker moves itself only when it would sleep, never mid-batch. The first six moves are logged ("[rehost] the
    backend's worker to hardware thread ...").
  - The chain is walked as built in both turns (hw60's mode 2, the chain on the main thread, is retired).
  - The trade-off: hardware thread 4's job worker gets less time there.
  - F360_JC_AB=0 turns the A/B off; F360_BE_HW=<n> places the worker outside mode 2.
- **New walk profile regions** split "binds queued": "draw call: before its vertex block (layout test, prefetches)",
  "draw: the census", "draw: texture binds from an earlier frame".

**What to look for in hw62's log:**

1. The A/B line ("as built" against "the backend's worker on hardware thread 4"): frames a second in each turn.
2. The image 5 parts line, and the main thread's import wait.
3. The walk's busy share and its profile.

**Staged:** E:\Apps\forever360\f360.xex (work/hw62/f360.xex, SHA-1 8722a78c66b8623f75dccc6a91002a11b74edbf1, 8,478,720 bytes). PC checks: pc62n (the texture table, the plans), pc62v (verify mode, image 5 in parts: 0 differ), pc62w (normal play, frames correct).

## 2026-12-10: hw61 staged (the 1280x720 targets drawn at 672 rows; hw60's chain walker race fixed)

The user, before running hw60: go ahead with rendering slightly under 720p so the frame fits the 360's 10 MB eDRAM in
one piece. hw61 is hw60 plus the changes below (hw60 was staged but not run on the console).

**What fitting eDRAM is worth (a correction to the last report):** the last report said fitting would "roughly halve" the
two heaviest passes. This project's own measurement says otherwise. hw47's band A/B: a third band adds 0.04-0.4 ms a
pass, so fitting eDRAM saves under 1 ms a frame; the two-colour passes are limited by their pixels, plus a fixed cost
per pass (~2.5 ms for a one-draw 1280x720 pass: the targets drawn back and resolved). At 672 rows, each 1280x720 pass
has 6.7% fewer pixels, on top of the banding saved. hw59's 1280x720 passes are nearly all of the GPU's 33-41 ms a
present, so expect ~2-4 ms a present less. The GPU was not hw59's limit (the CPU side was, at ~16 frames a second);
this cut matters once that side nears 30.

**In hw61:**

- **The 1280x720 targets drawn at 672 rows** (rsx_vulkan_backend.c vk_rs_*; F360_RENDER_ROWS=672 in f360_defaults.h,
  16-719 picks the rows, 0 draws them at 720 as before):
  - A 1280x720 colour or depth target is made 1280x672. The engine keeps 720 rows: viewports' y and height and
    scissors are scaled by 672/720.
  - The guest's writes into a target (color_target_write, the seed upload) are resampled to the nearest row. Readbacks
    (guest reads, depth reads) map each of the engine's rows to its nearest image row.
  - Depth snapshots and depth-as-colour are sized to the image's rows.
  - The present samples the 672-row image with its linear sampler, stretched to 720.
  - No game fragment program reads the pixel position (WPOS: none in work/shaders), so no shader changed.
  - eDRAM: three 1280x672 surfaces are 3 x 672 of eDRAM's 2,048 tiles (at 720: 3 x 720 = 2,160), so the two-colour
    passes are no longer banded.
  - Look: a 7% vertical stretch, slightly softer thin horizontal lines and text. PC captures (half size) show every
    screen correct: the loading screens, RoboKing's instructions, the tutorial boxes, the pause menu.
- **hw60's chain walker race fixed** (cellSpurs.c, patch 0003):
  - The bug: pc61a (672 rows) hung at the first level's start. The main thread waited on flag 0x11B12500 for good,
    with no walk after the walker's 10 s report line. pc61r0 (rows off) and pc61s (rows on, SPURS_JC_ASYNC=0) passed.
  - Cause: hw60's walker took any run it found pending right after a walk (`during`) as one that walk had answered. The
    chain, by its hash, looked as the walk left it, so the run was skipped. A kick made while the walker signalled or
    wrote its report was dropped, and so were the jobs that set the main thread's flag. The hw60 console build has the
    same race.
  - Fix: kicks are counted (s_jc_kicks_seq) after the run's commands are written. At its END a walk reads the count,
    then reads the END again; if the END has changed, the walk goes on. A run is skipped only when no kick has come
    since the last walk's END.
  - Safety net: a skipped run that is still the chain's last, 30 ms on, with a PPU thread blocked in an event flag
    wait, is walked after all, from the entry. This covers a chain written again identically while the walk before
    read its END, which a hash cannot tell apart.
  - The report line adds "skipped runs walked after all for a flag waiter (hw61) N". SPURS_JC_TAIL_MS=<ms> (a test)
    waits after each walk.
  - pc61c (672 rows, walker on): to flip 6,000 through both scene changes, no blocked waits. 749-1,197 of ~5-6,500
    walks a 10 s skipped, the safety net 0.
  - pc61t (SPURS_JC_TAIL_MS=3, the window made wide): 0-2 skipped a 10 s, no hang, the safety net 0.
- **Why the scene's passes break up** (rsx_vulkan_backend.c, every 600 flips): "passes begun again on the same targets
  within a frame (hw61) N, by the line that ended the one before: L<line> n ...; other N. On the same first colour with
  other targets N: L<line> n ...; other N".
  - Why: hw59's pass trace has five two-colour 1280x720 passes a frame on one image (19B70000). Two of them hold one
    draw each, at ~2.8 ms of GPU apiece. Each pass's first texture is a new allocation, 64 KB below the last
    (177C0000, 177B0000, ... across frames), so something is made per pass.
  - On the PC (pc61d, in play from flip ~3,600, per 600 flips):
    - ~300 restarts on the same targets after the batch's forced submit (vk_eng_flush_async: a full vertex ring), about
      one a rendered frame;
    - 2-63 after texture creates, 1-14 after uploads into the batch (vk_eb_upload);
    - ~300 passes on the same first colour with other targets, closed where the targets changed: the scene's one-colour
      full-screen pass on the main image, then the two-colour passes again (hw59's passes 9 and 10).
  - The console's line says what ends its passes. Merging them is the next GPU job: each pass loads and resolves both
    1280x720 colours and the depth.
- **A batch near its end submitted where a pass ends** (rsx_vulkan_backend.c vk_eb_early; F360_EB_EARLY=<percent>,
  default 50, 0 off):
  - Past half its draws, sets or any ring, the batch is submitted at the next draw that begins another pass. The
    forced submit (1,024 draws, a full ring) then rarely lands inside a pass.
  - hw59's console made ~1.1-1.4 submissions a frame at up to 1,024 draws each (busy views: 932-1,222 draws a flip);
    each one inside a two-colour pass costs the pass after it a load and resolve of the targets.
  - The 600-flip line adds "Batches submitted early where a pass ended: N".

  - pc61e (in play, per 600 flips): restarts after the forced submit 0 (pc61d ~300); 300 batches submitted early;
    every capture correct, play with the katamari included.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 38c83b73e86e238df090e93627bda4edc9d6213a (8,462,336 bytes). Patches 0003
and 0007 regenerated; all ten reverse-apply, 86/86 files.

## 2026-12-10: hw60 staged (the job chain walked off the main thread; the kept index runs on the console)

The user, on hw59's console run: the gain was only a few frames a second, but the average is dragged down where a complex
part of the level is in view; facing a wall or fewer objects it feels nearly 30. Passed on a porter's advice (from
Dreamcast work): don't hold out for bit-exact numbers; approximations with tiny error are fine in a game, and the gains can
be large. Katamari is a simple game; native rewrites and 360-specific optimisations should change neither play nor looks.

**hw59's console run (work/hw59/console):**

- **The A/B (the job worker beside the main thread in or out):** gameplay windows from 130 s, 16.2 frames a second in (9
  windows), 15.6 out (8): no difference. Dropped; the worker stays in.
- **Image 5** at 0.53-0.59 ms a job (hw58 1.23-1.30), 2.0-3.4 s a 10 s, 85-89% of its samples in the native loop, ~137
  objects a job, "GETs through the channel 0, jobs left lifted 0".
- **The frame rate follows the draws a frame:** the walk tops out at ~12-14,000 draws a second (1,222 draws a frame:
  11.7 frames a second; 484: 20.2). In the busy views the walk is busy 70-95% of the time, ~65 us a draw all told (600
  flips at 932 draws a flip: 25.0 s in the draws, of it vertex fetch 8.7 (the program's inputs 2.15, references 3.47,
  plan 2.90), textures 3.6, the backend's draw 4.3; 12.5 s outside them, ~21 ms a flip: ~98,500 method words a flip,
  ~45,000 plain runs at 1.1 words a run).
- **The index cache was off on the console:** "index runs kept: 0 taken again" (hw47 left it out with inaccessible
  pages); the index scan alone 5.8-7.0% of the walk's samples.
- **The main thread (t1) a 10 s:** cellSpursRunJobChain 34-42%, syscalls 16-30% (its semaphore wait on the walk 6-17%),
  game code 35-42%. Inside the chain: waits at SYNCs 0.5-0.8 s, at lists' ends 0.6 s, its own jobs ~1.7 s, ~1 s more in
  the walk's own work (resume hashes, set-up; ~60 us a run at ~93 runs a frame).
- **The GPU:** 33-41 ms a present (two tiled two-colour 1280x720 passes of 12.3 and 8.7 ms, full-screen passes ~14 ms):
  not the limit yet, but near 27 frames a second's worth.
- **The sound engine:** 4.6 s of work a 10 s, waiting 57% of its samples; DMA 214 MB a 10 s (hw54 730).

**In hw60:**

- **The job chain walked by a thread of its own** (cellSpurs.c jc_async_kick, jc_walker; SPURS_JC_ASYNC=1 in
  f360_defaults.h): Run marks the chain pending and returns at once; the walker (rehost_xsdk.c F360_HW_CHAIN: hardware
  thread 1, priority -1, below the game's threads there and above the job worker; F360_JC_HW=<n> moves it) walks on from
  where the last walk ended. A run that came while the walker walked, when that walk already took everything (the prefix
  the same, the END still in place), asks for nothing more: on the PS3 a kick to a running chain is nothing more to do, and
  a walk from the entry would run every job again (jc_resume_t.coalesce). The loader's item copies (image 10, binary
  0x563200, read straight after the run: hw06) still run before Run returns: Run scans the chain from its entry to its
  END (command words and job headers' binaries only, no hashing) and walks it on the running thread, once the walker has
  stopped, when it holds one (SPURS_JC_SYNC_BINS names the binaries). Join waits for a pending run too. The walker's wake
  is atomic flags, the lock taken only when it sleeps (xsdk's rwlock is a mutex and a broadcast).
- **The A/B, mode 2: the chain walked on the main thread** (as hw59), in turns of 10 s with the walker's thread once the
  first level plays (spu_workload.c; F360_JC_AB=0 turns it off; the PC's default is off). "[spuprof] the A/B's turn these
  10 s: <as built | the chain walked on the main thread> (hw60)". "[jobprof] the chain's runs these 10 s (hw60): N kicked
  to its walker, which walked N times (T s) and found nothing new N times; N walked on the running thread for the
  loader's jobs, N for the A/B; N scans, C commands a scan, T s; the walker woken from sleep N times".
- **The kept index runs with inaccessible pages** (rsx_draw_engine.c dc_fused_index_cached): a miss takes the token
  first, then reads the run between eng_wt_peek and eng_wt_peek_end (the texture check's way); a hit reads nothing of the
  guest's. Two ways of 2,048 sets (hw43's 1,024 direct-mapped slots collided at ~500-900 runs a frame), the older way
  given up, 2 MB of indices at most. The PC with the console's tracked window (F360_WT_NOACCESS=1, pc60a) still kept
  none: this game's index buffers are in main memory, outside RSX local memory, so the tracking never watches them.
  Those runs are kept by six sampled words (the first, the last, four between) and read in full every 32nd use; a run
  rewritten in place with those six words unchanged would draw as before for at most 32 uses (an index buffer is a
  model's, written once). F360_IXC_SAMPLED=0 turns it off. pc60b: 224,411 runs taken again and 9,675 read in 600
  flips (96%), 67 KB kept. "index runs kept: N taken again (N by sampled words), N read (N through opened pages; K KB
  kept)".
- **Plain runs** (rsx_dispatch.c): the run's effect test from a table of plain-run lengths (one load, where it walked the
  run's methods' bits), and the FIFO's lines ahead prefetched in rsx_dispatch_plain_follow, as the walk's loop does.
- The hw59 A/B (the worker beside the main thread out) removed.

**On the approximation advice:** the console already runs the SPU code's floats as the Xenon's own VMX floats (since
hw25, SPU_VMX_APPROX_FLOAT: an estimate and one Newton step, as RPCS3 does by default, not the SPU's bit-exact tables) and
its doubles as the host's (hw43b), the native job code included. What holds the frame now is not arithmetic: it is the
renderer's per-draw bookkeeping (method words, state, vertex and index handling) and the main thread's chain walk, which
are exactness of a different kind (whether a draw is drawn right). Approximations stay welcome where they pay; the next
candidates are in the GPU's two tiled passes (a slightly smaller render size that fits eDRAM in one tile).

**Not done, and why:**
- Image 5's loop in raw VMX: already on approximate floats; ~3 s a 10 s on the workers, off the main thread now.
- The fetch plan kept across different vertex offsets (set up anew for 80% of draws, ~5 us each), and the fragment
  program's constants (~2.8 us a draw): next, with the walk's next profile.
- The sound engine's FFT: the engine waits 57% of its samples; it doesn't hold the frame.

**Read first in hw60's log** (work/sum60.py <log> prints each 10 s and the A/B's two halves):

- The A/B: frames a second in the two halves ("as built": the walker's thread; "the chain walked on the main thread":
  as hw59), and t1's cellSpursRunJobChain share in each (hw59 34-42%).
- [jobprof] "the chain's runs these 10 s (hw60)": walks, the walker's seconds, "found nothing new", the loader's runs
  walked in place (should be ~0 in play), commands a scan.
- "index runs kept: N taken again (N by sampled words)": most draws' runs should be taken again; the [where] index scan
  share (hw59 5.8-7.0%) should fall.
- [where] the walk's shares: "plain runs one after another" (hw59 8.3%).

**PC checks (the tutorial route, hidden, F360_WT_NOACCESS=1 as the console's window):** pc60a (150 s, the async walker:
~4,700 runs a 10 s kicked to it, ~3,100 walks, ~560 found nothing new; the loader's runs walked in place at the scene
load, 0 in play; ~22-45 commands a scan, under 0.01 s a 10 s; through to flip 9,000, no halts); pc60b (the sampled
index runs: 96% taken again); pc60c (120 s, captures 2,700-4,200: the load, RoboKing's assembly instructions, the
tutorial text and the pause menu drawn right; the route's START presses pause the room, as in pc57h/pc58r). PC times are
not a guide to the console's.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 91a2dc2b0567cffa91af1bb2cb0ee6c1cb3ce03e (8,458,240 bytes; work/hw60).
Patches 0003, 0006 and 0007 regenerated (the old ones in work/*-before-hw60.patch); all ten reverse-apply, 86 of 86
files.

## 2026-12-10: hw59 staged (image 5's object loop native; an A/B of the job worker beside the main thread)

The user, on hw58's console run: a major improvement; the sound smooth and continuous, the song playing through
gameplay, only some sound effects slowing when the frame rate drops; a slower RoboKing level handled well, "nearly
playable". Asked for: go after whatever holds the game back from 30 frames a second, always take the bigger jobs, rewrite
everything and cut the cost of everything.

**hw58's console run (work/hw58/console):** the level at 12-18 frames a second (hw56b 10.7-14.5). The main thread (t1) a
10 s in play: cellSpursRunJobChain (NID F31731BB, ~14,000 walks) 41-48%, game code 33-40% (~25-28 ms a frame), syscalls
13-25% (the render thread's semaphore at 0x2CBFC, the flip pacing's usleeps at 0x36B6B4/0x36B720). Inside the chain: t1 ran
~1.4 s of jobs itself (0.8-0.95 s of it image 5's, at SYNCs), waited 0.6-1.05 s at SYNCs and 0.66-1.9 s at lists' ends.
Jobs a 10 s: image 5 3.7-5.2 s (3,000-4,000 jobs at 1.23-1.30 ms), image 1 1.7-2.3 s (21,000-30,000 at 0.07-0.08 ms),
image 4 0.7-1.0 s, image 8 0.3-0.8 s, image 2 0.3-0.5 s, images 7 and 9 ~0.13 s each. Image 5 was about half of all job
time, and t1 waits for it at SYNCs. The walker A/B (it takes a list's jobs, or leaves them to the workers) came out even.
By runner, image 5 a job: the worker on hardware thread 1 1.10 ms, on 4 1.15-1.22, on 5 (beside the sound engine)
1.77-2.73. The sound engine: 3.0-5.4 s of work a 10 s, waiting ~71% of its samples; its FFT passes (the bucket after the
call returning to 0x0C110) ~10% of its running samples.

**In hw59:**

- **Image 5's object loop native** (console/native/f360_native_jobs.c img5_loop_native, the label 0x14D8 in 0x0D18;
  tools/native_jobs.py renames 0x14D8 and 0x16B0 to _lifted and puts an SPU_DIRECT at 0x0D18's inline label). Per object:
  the next object's two GETs (32 and 64 bytes) as copies from guest memory into the other half of the double buffers (the
  lean channel path's copy without the command's bookkeeping; a page the committed bitmap lacks goes through the channel
  with a tag wait), the object after that prefetched, then the distance (frsqest, fi, one Newton step), the box corners
  (0x0B68's arithmetic) and the two plane sets (0x0A40's) in line, the plane sets and corner masks read once a batch. The
  channel's tag wait once at the start (the setup's GETs of object 0). Shapes it wasn't written for (checked at entry) run
  the lifted loop. [spuprof] adds "image 5 objects N (GETs through the channel N, jobs left lifted N)".
  hw58's console: 0x14D0 (the loop's DMA) 24% of image 5's samples, 0x3E150 (the DMA marker) 30%, 0x30A40/0x30B60 (the
  natives it called) 30%, all of it this loop.
- **The A/B: the worker beside the main thread** (cellSpurs.c jc_pool_worker, spu_workload.c): in turns of 10 s once the
  first level plays (1,800 frames), the job worker on hardware thread 1 (t1's core; the busiest worker in hw58) takes no
  jobs. The question: does it slow t1's game code (hw58 ~25-28 ms a frame, hw43's [where] ~20) more than its jobs help.
  rehost_xsdk.c f360_thread_place_hw returns the hardware thread. F360_HW1_AB=0 turns it off (the PC: =1 turns it on, with
  worker 3 standing in). The A/B line is now "[spuprof] the A/B's turn these 10 s: <as built | the worker beside the main
  thread out> (hw59); so far: <each> N s, F frames a s, the chain's walker waiting W%", and "job image N by the A/B's
  turn". The walker takes a list's jobs again on the console (SPURS_JOB_WALKER=a for its A/B).
- **Verify of a block entered at a label** (F360_NATIVE_JOBS=2): the lifted loop comes back to 0x14D8 after every object
  (0x13A8's end), so the whole-function check nested an object deep and compared little. Now each batch on its own: the
  native loop, then the lifted one from the same state (its returns to 0x14D8 go straight on, lifted), both stopped at
  0x16B0 (the loop's only exit), the local store (but the 16 KB below sp) and r1, r84, r90 compared. nf_verify_whole_at
  also takes the frame slot of a function's return pc, for a native entered at a label (0x0D18 keeps it at entry sp + 16).

**Not done, and why:**
- The sound engine's FFT double pass (0x0C7D8) by hand: ~10% of the engine's running samples, and the engine is no longer
  near its hardware thread's limit (3-5 s a 10 s); it doesn't hold the frame.
- A fast path in spu_indirect_branch for each job's constructor list (the 0x00620 bucket): 2.5-13% of images 1, 2 and 8,
  ~0.1-0.15 s a 10 s in all.

**PC checks (the tutorial route, 150 s each, hidden; F360_NATIVE_JOBS=2):** pc59v (the whole-function check, before the
fix: the drain ran on past the job's end, so no compares); pc59v2 (the return pc from the frame: 1.5 million checks, 0
differences, but nested an object deep); pc59v3 (each batch at 0x16B0): 24,513 batches, 0 differences, no halts, image 5's
job rate as pc58s's, through the route to flip 9,000. The A/B is console-only ([spuprof]'s sampler section), so the PC
didn't run the worker's turn out. PC times are not a guide to the console's.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 72cfd73f3c9e8590b8b2674faf041f13257a17af (8,450,048 bytes; work/hw59).
Patches 0003 and 0006 regenerated (the old ones in work/*-before-hw59.patch); all ten reverse-apply, 86 of 86 files.

**Read first in hw59's log** (work/sum59.py <log> prints each 10 s and the A/B's two halves):

- [jobprof] image=5: ms a job (hw58 1.23-1.30) and the total a 10 s (3.7-5.2 s); [spuprof] "image 5 objects N (GETs
  through the channel N, jobs left lifted N)": the last two should be ~0.
- [jobprof] the walker's SYNC wait and its own runs (hw58 0.6-1.05 s and 0.8-0.95 s a 10 s).
- The A/B: frames a second and t1's game code in the two halves ("as built" / "the worker beside the main thread out").
- [time] t1: game code ms a frame (hw58 ~25-28) and cellSpursRunJobChain's share (41-48%).

## 2026-12-09: hw58 staged (hw57's native job code, the SPU DMA engines kept across jobs, the walker's own runs at SYNCs, the lifted SPU code's registers in locals)

The user, with hw56b's console log on the USB: decide the DMA work and put it in this build, with hw57's native job code.

**hw56b's console run (work/hw56b/console, 260 s):** the menus ~30 frames a second; the tutorial's level 9-14 in its busy
stretches (170-260 s: 10.7-14.5) and 17-24 in the lighter ones. The main thread is the limit: 59-67% of it in
cellSpursRunJobChain (NID F31731BB; ~12,000 walks a 10 s, most of one job), 30-36% in game code. The renderer's walk
thread was asleep 50% and its backend worker idle 79%; vulkan4xenon's replay never waited for the GPU. A 10 s in the level
(250-260 s): the walker waited 2.99 s at SYNCs for the jobs it sent off and 0.78 s at lists' ends; jobs: image 5 8.69 s
(3,768 x 2.31 ms), image 1 5.14 s (19,254 x 0.27 ms), image 8 1.05 s, image 4 0.94 s, image 2 0.69 s, image 7 0.49 s.
Runner 4 (the fourth worker, on hardware thread 5 with the sound engine) ran image 5 at 3.93 ms a job against 1.83-2.27 on
the others. The sound engine: 4.97 s of work a 10 s, waiting 52%.

**Image 1's 75-110 us PUT, found.** Image 1 issues one DMA command a job (its output PUT, ~620 bytes; 18,352 commands for
18,352 jobs a 10 s), and that command took 84-110 us, ~2.0 s a 10 s, while the copy itself (the 0x3E150 marker) had 1% of
its samples and the issuing block 0x0A48 66%. The time was before the copy: SPURS jobs ended with spu_mfc_release, twice
(spurs_job.c). Each took the MFC claim lock exclusive (on xsdk a mutex with a broadcast), freed the job context's engine
slot and bumped the engine lookup cache's generation. So each job's first MFC access found no engine (mfc_for: the claim
lock shared, then exclusive, a malloc), and every runner's next access after any other runner's job end missed the cache
and took the lock. ~34,000 jobs a 10 s on five runners: image 1 paid it on its only command, image 5 (28% of its samples
on its DMA block 0x14D8, where the lookups were counted) and images 2 and 8 (their DMA blocks, 72% and 59%) several times
a job. The lean way set its 0x3E150 marker after the engine lookup, so the samples showed the issuing block.

**In hw58 (deps/ps3recomp, patches 0003, 0005 and 0006):**

- **The engine kept across jobs** (spu_channels.c spu_mfc_job_end, called once at a job's end): a runner's context is a
  stack local at the same address job after job, so its engine slot stays and is put back to a new one's state
  (mfc_engine_init, what mfc_for makes), with no lock and the generation left alone. It is found through the caches the
  thread filled with the generation unchanged (so the slot is live); else it is released as before. SPU_MFC_JOB_KEEP=0
  releases as before.
- **The reserver set's lock only for a listed context:** spu_coh_unregister at a job's end only when the context reserved a
  line (coh_listed, set by its own thread).
- **The lean way's markers from the engine lookup on** (0x3E150 for a command, 0x3E170 for a tag update, which had none).
- **The walker runs queued jobs at a SYNC** (cellSpurs.c jc_async_wait): the async jobs (images 5 and 4) no worker has
  taken yet, as a worker runs them, and it sleeps only while the rest run. The jobs of a SYNC are independent (the workers
  run them in any order and at once). SPURS_JOB_SYNC_TAKE=0: the workers' alone, as before.
- **Logs:** [spuprof] "MFC engines these 10 s: N lookups the long way (the claim lock); job ends: N kept the engine, N
  released it"; the [jobprof] walker line adds "at SYNCs it ran N queued jobs itself, X s" (and its wait leaves those out).

hw57's native job code (image 4's main loop, image 5's box loops, image 1's skinning) is in this build too: it was built
but not staged last round.

**PC checks (the tutorial route, 150 s each, hidden):** pc58 (the kept engines): through the route, no halts. pc58b (with the walker's runs):
the walker ran 4,860 queued jobs itself a 10 s, its SYNC wait 0.48 -> 0.16 s a 10 s; no halts. PC times are not a guide to the console's.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 95ac50aebba363d35a2ff998cc5f58a76570d0d5 (8,441,856 bytes, 200 KB less
than without the promotion; work/hw58).
Patches 0003, 0005 and 0006 regenerated (the old ones in work/*-before-hw58.patch).

**Read first in hw58's log:**

- [spuprof] MFC engines: the long-way lookups should be a few a 10 s (task starts, thread exits), job ends nearly all
  "kept". Many "released" means the caches missed at job ends.
- [spuprof] job image 1: DMA, the us a command (hw56b 84-110); image 5's share on 0x14D0 and 0x3E150; images 2 and 8's
  DMA blocks.
- [jobprof] the walker's SYNC wait (hw56b 2.99 s a 10 s) and its own runs there.
- [time] t1: the share in F31731BB (hw56b 59-67%); the level's frames a second (beats).
- [spuprof] the sound engine's thread: its work a 10 s (hw56b 4.97 s, waiting 52%) and its samples in 0x0BA90; runner 4
  (hardware thread 5, with the sound engine) image 5's ms a job (hw56b 3.93 against 1.83-2.27 on the others).
- [jobprof] each image's s a 10 s against hw56b's (image 5 8.69, image 1 5.14, 8 1.05, 4 0.94, 2 0.69, 7 0.49).
- The promotion has no launch switch (it is the compiled code): if SPU work goes wrong only in hw58, the next build
  restores the files (promote_regs.py --restore) to tell.
- If jobs go wrong only on the console: SPU_MFC_JOB_KEEP=0 or SPURS_JOB_SYNC_TAKE=0 in the launch environment, and
  F360_NATIVE_OFF=<hex> for hw57's natives.

**The lifted SPU code with its registers in locals (tools/promote_regs.py, new):** the user: no more deferring the jobs
called too big; rewrite as much hot code natively as possible. The sound engine's hot code (0x0BA90's FFT passes, ~23% of
its samples, ~1,000 lifted lines) and all lifted job code get one mechanical rewrite instead of hand ports one at a time.

- What it fixes: the lifter stores every SPU instruction's result to the context (ctx->gpr[N]). GCC already keeps the
  values in vector registers (it can tell the context from the local store), so the cost is the stores (~2 instructions
  each with the offset) and the reloads where its 32 vector registers run out (the SPU has 128). hw56b's FFT pass at
  0x0C1D8: ~50 SPU instructions, 420 PowerPC instructions, 81 of them vector stores.
- What it does: each lifted function gets its registers as vector locals (f360_gt). A register is stored to the context
  only where something outside the function may read it: a callee's tree (its upward-exposed reads, to a fixed point
  over the file), a transfer's target, the caller after a return (the SPU ABI: r1, r3, r80-r127; r0), a stop, an
  indirect transfer, an interrupt check's taken path (everything). Calls are barriers (--barrier): what is still needed
  is stored before a call and loaded again after it, so GCC never holds a local across a host call (it has 12
  callee-saved vector registers and would save the rest to its own frame). Preferred-word reloads (pN) the lifter
  repeats after each label are dropped where the shadow is right on every path. A double-precision helper's statement
  (dfa/dfs/dfm/frds, which work on the halves through memory) stays on the context with its operands stored before it.
- Measured (console compiler, the same flags, per function): the sound engine's FFT passes 0x0C1D8 420 -> 225
  instructions, 0x0C3E0 306 -> 174, 0x0C5D0 326 -> 173 (the double-precision pass 0x0C7D8 768 -> 845, so it is the one
  pass not helped). Whole engine -6.4% with every function; 105 functions that grew are left as lifted
  (work/prm_skip58.txt; 0x0BA90 is kept promoted for its passes), -7.6%. The job images
  (every function, console compiler): 0x00539E80 -16.7%, 0x0055E480 -13.2%, 0x0055FA00 -9.2%, 0x00547200 (image 5)
  -7.9%, 0x00540700 -5.1%, 0x00541900 (image 4) -4.1%, the rest -0.1% to -3.8%; the 138 functions that grew are left
  as lifted (work/prm_skip58_jobs.txt).
- Tried first and dropped: a version that kept locals across calls with only each callee's tree's writes reloaded:
  -2.4% (GCC saved the live locals around every call itself); u128 (union) locals: 2.7x bigger code (GCC copies unions
  through memory in halves).
- Checked on the PC with --shadow (every write also stored through, a thread-local set of the registers the normal
  build would have stale; every context read the normal build makes, every local read and every dropped shadow checked):
  pc58q (every sound engine and job function promoted, natives on): the route to 9,000 flips, 18 captures, no reports
  from the sound engine; image 4's 300 were all functions the natives call after writing arguments to the context
  (writes the check doesn't see). pc58s (F360_NATIVE_JOBS=0, the *_lifted originals promoted too, --all): 9,000
  flips, 18 captures, 0 reports, no halts. Every function promoted is a superset of the build's selection (a function
  left as lifted stores everything). The first shadow run found the indirect calls' callee-saved registers (a DSP module through a pointer saves
  r81/r90 at entry): an indirect call now counts r0, r1, r3-r10 and r80-r127 as read.
- In place in work/spu_elf and work/spu_jobs/lifted (the file as it was beside it, .prepromote; each run starts from it).
  Restore (`--restore`) before tools/native_jobs.py or tools/lift_spu_jobs.py runs again. The PC build's sound engine
  is pc/build/generated_spu (regenerated at a reconfigure): promote it there for a PC check.

**Not done this round:** image 5's outer loop (DMA, double-buffered GETs, 0x13A8/0x14D8) as direct guest-memory reads;
the sound engine's double-precision pass by hand. Image 7's 0x06B0 is small (0.49 s a 10 s).

## 2026-12-09: hw57 built, not staged (hw56b is on the USB for its console run)

The user, after hw56b: why wasn't image 4's main loop rewritten natively too? If it's safe and worth it, rewrite the helpers and other safe areas across the whole game's code for the next build, and rewrite fully whatever can be, over several rounds if needed. The DMA work is decided from hw56b's log and goes into the same next build.

**Which code can be native.** The game's PPU code already runs natively: it is re-hosted on the same instruction set, not translated. The lifted code is the SPU side: the 10 SPURS job images and the sound engine (nuSound2). Per job image, hw55's console (work/hw55/console, 1062 s): image 4 ~3.6 s of worker time in every 10 s, image 1 ~3.0, image 5 ~2.4, image 8 ~0.8, image 2 ~0.5, image 7 ~0.26, image 9 ~0.13.

**Native in hw57 (console/native/f360_native_jobs.c), all checked against the lifted code on the PC:**

- **Image 4's main function** (0x40A0, the per-triangle loop): the set-up and the per-hit helpers stay lifted and are called as the code calls them (0x2B18, 0x0E10, 0x3FD8, 0x0920, 0x1DF0, 0x1C68, 0x35F0, 0x2570, 0x3670, 0x1390, 0x18C0, 0x3AF0); everything per triangle is native, with M's rows in registers. Values the lifted callees read go to the frame where the code puts them.
- **A whole-function verify** (F360_NATIVE_JOBS=2): the native function runs on a copy of the registers and local store, then the lifted one on the original state (its results stay); every quadword of local store but the 16 KB below the entry stack pointer, the link, the stack pointer, r80-r127 and the return pc are compared.
- **Image 4's hit path:** the PC's routes give image 4 no hits (262,808 triangles in the tutorial, 0 hits), so the per-hit code went unchecked. F360_NATIVE_HITTEST=1 (PC, with verify) rewrites the first triangles after 0x2B18 reads the job's buffers: up to 20 pairs of large triangles across the job's segment at mixed depths, both windings, so hits fill and wrap the 16-record ring and the nearest-hit skip and the 16-record cap run. 0x2B18 is a wrapper for this (off: the lifted call).
- **Image 5's box loops:** 0x0A40 (a box against 6 planes: 2 inside, 1 crossing, 0 outside) and 0x0B68 (a box's 8 corners through a matrix, divided by w; the min and max). hw55: 0x0C80 18.7%, 0x0AC0 10.2%, 0x0B50 4.7%, 0x0A50 3.0%, 0x0B70 2.8%, 0x0A40 2.5% of image 5's samples. Its outer loop (0x13A8/0x14D8, 22%) and 0x3E150 (23%) are DMA.
- **Image 1's skinning loop** (0x07B0-0x0A48 of 0x06B0): per vertex a position and a normal through each matrix of positive weight, summed by weight, written back in place. hw55: blocks 0x07D0, 0x09B0, 0x08D0 had 29% of image 1's samples. The function 0x06B0 has the loop inline: tools/native_jobs.py now also sends a function's inline copy of a native block to it (REDIRECT: an SPU_DIRECT at the label).
- **F360_NATIVE_OFF=<hex>[,...]** keeps the named functions lifted (by the address in their name: 40A0, 0A40, 0B68, 07B0, 3D38, ...), to find a bad one on the console without a rebuild.
- The [spuprof] native line adds "image 4 triangles N, hits N" a 10 s.

**PC verify runs (F360_NATIVE_JOBS=2, the tutorial route):**

- pc57v (150 s): image 4's main 6,950 jobs, 0 differences.
- pc57v2 (150 s): image 4's main 20,141; image 5's 0x0A40 7.2 million, 0x0B68 3.6 million; 0 differences.
- pc57h (120 s, F360_NATIVE_HITTEST=1, one pair): 15,333 image 4 jobs, 1,405 hits, 0 differences.
- pc57h2 (150 s, F360_NATIVE_HITTEST=1, 20 pairs): image 4 15,352 jobs with 38,360 hits (20 a job: the ring wraps, the cap
  applies); image 5 6.0 and 3.0 million calls; image 1's loop 84,340 jobs; 0 differences.
- pc57n (150 s, F360_NATIVE_JOBS=1): through the tutorial's level, no differences or halts logged; in a 10 s: image 4's main
  3,212 jobs (179,872 triangles, 0 hits; one hit came up on its own earlier), image 5's 0x0A40 1.06 million and 0x0B68
  530,000 calls, image 1's loop 18,867 jobs. PC times are not a guide to the console's.

**Not native, and why:**

- Image 1's 0x0A48 block had 53% of its samples: its output put and whatever follows until the job's end; image 1 took 41 us a command the long way in hw55, and hw56's decline counters say why. The DMA work.
- Image 2's 0x3D00 (78%): two GETs with tag waits and one matrix product. Image 8's 0x1478 (36%) and 0x1704 (29%): DMA issue loops and tag waits. The DMA work.
- Image 7's 0x06B0 (56% of ~0.26 s a 10 s): straight-line set-up, a later candidate.
- The sound engine: hw56 cut the reverb's impulse 2.6 s -> 250 ms; its hot code is read from hw56b's profile.

**Console build** (work/build_hw57.log, work/hw57/f360.xex, SHA-1 0fe50074054d78107e96ae79fd7a5c5aebefef97): the native strings and the 27 renamed lifted functions are in the ELF. Not staged: E:\Apps\forever360 keeps hw56b until its log is back; the staged build after it adds the DMA work.

## 2026-12-09: hw56b staged (replaces hw56 before its console run)

The user, while hw56 was being staged: don't wait for a log to measure one change; take on the jobs held back as too big, starting with image 4's native rewrite, and rewrite natively as many suitable parts of the game as possible.

**Image 4 native (console/native/f360_native_jobs.c, tools/native_jobs.py):**

- Image 4 (binary 0x00541900, ~3.6 s of every 10 s in hw55's levels, 0.77 ms a job) is compiled without optimisation. Its main loop (0x40B0; blocks 0x4470, 0x4760, 0x4628) runs each triangle's vertices through a matrix and tests 2D edge functions, most likely the katamari against the level's mesh. Its vector class's helpers go through the stack in local store for every argument and temporary, and every trivial constructor is a call. In hw55's sampler, 0x3D30 (vec4 x mat4) took 42%, and 0x0900 took 20%: that is the constructors 0x0978 and 0x0810, whose bodies run after the empty call 0x0900. 0x0920 took 4%, and 0x0790 3.6% (0x0798's callers).
- 22 functions are native now: vec4 x mat4 (0x3D38), mat4 x mat4 (0x3FD8), copies (0x3558, 0x3518), the constructors (0x0920, 0x07B8, 0x0810, 0x0978, 0x0DA8, 0x0E10), the empty 0x0900 and 0x0798, dot products (0x1730, 0x1CA8, 0x1D28), length squared and length (0x1BB0, 0x1C20, with the library's square root 0x4BB0), subtracts (0x3A80, 0x1D80, 0x1DF0), abs (0x0F90) and the tolerance compare (0x0FD0). Each uses the same SPU helpers (spu_fm/fma/fa/shufb/cwd ...) in the same order as the lifted code, so the results match bit for bit; the stack traffic, frames and call overhead are gone.
- tools/native_jobs.py renames each replaced lifted definition to `<name>_lifted`, so the call sites, the job's address table and the dispatcher all reach the native one. It is idempotent, and tools/lift_spu_jobs.py runs it after a relift.
- **F360_NATIVE_JOBS:** 1 (the default) runs the native functions. 0 runs the lifted ones. 2 runs both: the lifted result stays, and the native one is compared with it ("[native] ... differs" lines).
- The console's [spuprof] report carries a "native job code" line: calls to each function in each 10 s, and the counts in verify mode. The PC prints it with SPU_JOBPROF.
- The sampler shows native time at 0x30000 | address (0x33D38 is the native vec4 x mat4). The caller's code after a native call stays in that bucket until its next block.
- **PC verify runs** (F360_NATIVE_JOBS=2, the tutorial route, 150 s):
  - pc56v and pc56v2: 3.1 million vec4 x mat4 calls and 3.1 million point constructors, 0 differences.
  - The scalar returns of 0x0F90 and 0x0FD0 differed only in words 1-3. The -O0 code stores its argument into its frame with cwd/shufb, so those words are whatever the frame held, and callers read only the preferred word. Scalars are now compared on that word.
  - pc56v3: all 22 functions checked, 0 differences: vec4 x mat4 and the point constructor 3.1 million each, the other
    constructors 262,144 each, and the rest 8,192-65,536 each.
  - Calls in each 10 s of the tutorial: vec4 x mat4 281,000, point constructor 301,000, 0x0900 335,000, 0x0798 60,000;
    the rest 1,100-6,500.
- **PC native run** pc56n (F360_NATIVE_JOBS=1): 150 s, through the tutorial's level without errors; image 4's jobs at 0.03 ms (0.06-0.07 in verify mode, which runs both), 190,000-740,000 vec4 x mat4 calls in each 10 s. Staged: E:\Apps\forever360\f360.xex, SHA-1 19ada680a672edc7bda501f1fbe67413a52a2b6d.

**A fourth job worker on hardware thread 5** (SPURS_JOB_WORKERS=4, rehost_xsdk.c k_job_hw {0, 4, 1, 5}):

- hw55's chain walker waited for jobs 41% of the time.
- Hardware thread 5 is the SPU threads'. hw55's sound engine kept it ~90% busy, and most of that was the 2.6 s reverb, which hw56 cut to 250 ms.
- The new worker runs at -2, below the sound engine, so it takes the hardware thread only while the engine sleeps. Workers take one job at a time from the shared list, so a slow worker holds at most one job.
- It costs a 2 MB stack and one 64 KB-page SPU context; hw55 had 9-11 MB free in levels.
- SPURS_JOB_WORKERS=3 puts it back.

**Also:** hw55's sampler shows MFC command issue (marker 0x3E150) at 33-43% of images 1, 2, 5 and 8's time. Images 2, 5 and 8 issue at 2.0-2.4 us a command, for 53-141 bytes on average. hw56's lean-path decline counters will show whether those take the lean way; that decides next round's DMA work.

**For the console run:** the same as hw56 (King's select screen after a level, the level music, the reverb, the item view and the planet), plus the [spuprof] native line, image 4's ms a job (0.77 in hw55), the walker's wait (41%) and the frame rate (14.6).

## 2026-12-09: hw56 staged

hw55's console (work/hw55/console): stuck on the King's select screen after a level (not frozen; buttons did nothing; the user left with the guide button). The user: be bold, whatever it takes for 30 frames a second; take on the jobs held back as too big.

**What hw55 showed:**

- **The stuck screen is cellAtrac's.** The game's ATRAC streamer (decoder thread 0x4131B0, feeder 0x413100) asks cellAtracGetChannel/GetVacantSize of a handle whose SetDataAndGetMemSize failed: the whole-file image malloc of a 5-17 MB BGM.nub track in the 48 MB host heap failed with nothing logged, and the slot kept the old stream's binding. The decoder then waited on its condition (0x413224) for data that never came, and the menu waited on the decoder. Level music most likely never played in hw51-hw55.
- **The sound engine is the reverb.** Game::SoundCtrl::Initialize (0x1778D0) loads /IR/Impulse17.wav (stereo, 16-bit, 24 kHz, 62,754 frames = 2.6 s) and passes its frame count (0x1779EC: srwi r0,r0,2 of the header's data size) to the engine's reverb set-up (0x4683a0 size, 0x466400 allocate, 0x4683b0 init). The impulse: -14 dB by 0.5 s, -20 dB from 1.0 s to 2.2 s.
- **Image 1's closing PUT** (block 0xA48, 64% of image 1's samples; 41-49 us a command, ~1.0-1.4 s of every 10 s): "[spu-dma] SKIP PUT img=1 ... ea=0x21D98400 ... EA not committed". mfc_ea_range_committed asks the kernel about the 64 KB block's first 4 KB page, and on the console that page can be a texture write tracking made inaccessible (PAGE_NOACCESS): the block never reached the committed-page bitmap, every PUT into it paid NtQueryVirtualMemory and was then dropped. Image 1 writes per-object data into RSX local memory there; the dropped writes may be behind the empty item view and the missing planet (both appeared after hw47's inaccessible-page tracking).
- Jobs a 10 s in levels: image 1 ~4.0 s (20,000 jobs), image 4 3.6 s, image 5 2.1-2.7 s, image 8 0.8, image 2 0.6, image 7 0.4. Image 4's hot block (0x3D38, 49%) is unoptimised SPU code: every value goes through its stack in local store.
- The walk sleeps 20-50% of level time: the game's jobs limit first.

**Built (hw56):**

- **cellAtrac** (libs/codec/cellAtrac.c, work/fix56_atrac.py): SetDataAndGetMemSize checks everything before it binds a slot and logs every failure; a track over 4 MB (or F360_ATRAC_RING=1) streams from the game's own ring buffer instead of a whole-file copy, with the loop's restart found by its RIFF header or by fingerprints of the first lap's frames ("[cellAtrac] stream ... lap N: the title went on from file offset ...").
- **The reverb's impulse cut to 250 ms** (console/rehost/rehost.c, F360_REVERB_MS, console default 250, 0 = the whole 2.6 s): li r0,6000 in place of the shift at 0x1779EC, so the engine sizes and convolves 6,000 frames instead of 62,754. Logged: "[rehost] the reverb's impulse: the first 250 ms". The tail ends where the impulse is still at about -9 dB: a shorter, drier room.
- **SPU DMA into tracked pages** (runtime/spu/spu_dma.h, spu_channels.c, libs/video/rsx_draw_engine.c, work/fix56_wt.py): an inaccessible page inside write tracking's window counts as committed, and every SPU PUT first calls rsx_wt_unprotect_range (g_spu_put_pre_hook): its pages opened, marked written, not protected again for 64 frames, with no fault.
- **Why the lean channel path says no** (work/fix56_spu.py): "[spuprof] image N, the lean way: took T, declined D: <reason> n; ..." each 10 s, per image (the bitmap's miss is a reason of its own).
- Not done yet: per-draw setup onto the backend's worker, native versions of the hottest job code (image 4's 0x3D38, image 5's 0x14D0/0xC80/0xAC0), a fourth job worker on hardware thread 5 now the reverb leaves it room.

- PC tutorial (work/run/pc56a, F360_DMA_FAST=1, F360_ATRAC_RING=1): 9,000 flips in 150 s as before; no refused SPU DMA, no faults; the title music streamed from the ring with 0 bad frames.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 c913623f82c68c11eb5c8420f786b2507abb4f2d. Patches regenerated (0005 now carries the two SPU tests' new symbols).

**Read first in hw56's log:** "[spu-dma] SKIP" (should be gone); image 1's ms a job and "job image 1: DMA ... us each" (hw55 0.19 ms, 44 us); the sound engine's share of HW5 and taskset DMA MB (hw55 ~90%, ~750 MB); image 4/5 ms a job on runner 1 (HW4, beside the sound engine); level frames a second; the "[cellAtrac]" lines at level starts and ends; the lean-way decline lines.

## 2026-12-05: hw55 staged

hw54's console (~20 min, work/hw54/console, 14.6 frames a second over the run; level windows mostly 9-14, ends of levels 20-22): no crash. The user: frame rate follows the number of objects (small katamari = many small objects = slowest; the end of a level fastest; the gingerbread house and the room clean-up fast), and asked whether a lower target with frame skip or interpolation could be a fallback.

**What hw54 showed:**

- **The sound engine's DMA** ([spuprof] taskset 10071900 DMA): ~500 MB of GETs and ~230 MB of PUTs a 10 s, almost all 4-16 KB, 95% of it in the 2 MB at 0x12100000-0x122FFFFF; repeats of the same EA/LS/size only ~1%. The engine is Namco's nuSound2 (SPU image bnusCoreSpu.elf, Siren14 voice codec); Game::SoundCtrl::Initialize loads /IR/Impulse17.wav (2.6 s, stereo, 24 kHz) and allocates "Reverb memory": a convolution reverb's partitions at 48 kHz stereo are ~2 MB, so that region is most likely the reverb. Its FFT loop is 0xBA90 (35% of the engine's samples after its call at 0xC10C).
- **SPU jobs spend a third or more of their time issuing transfers**: the channel markers (hw52) put image 5 at 3E150 (MFC_Cmd) 34%, 3E170 (tag update) 9.5%, 3D180 (tag status) 2.2%; images 1/2/7/8 at 37-58% in 3E150. Timed: image 5 406,000 commands a 10 s at 2.23 us (53 bytes each), tag waits 0.74 us; the sound engine's tag waits 1.3 us. In the console ELF the way there is ~1,000 instructions: spu_wrch_u32_body -> spu_mfc_atomic -> f360_spu_dma_watched -> mfc_for (412 instructions, three __emutls_get_address calls, each pthread_getspecific -> KeTlsGetValue) -> mfc_channel_write (3,264 instructions inlined: spu_ls_watch_list, a fourth thread-local, memcpy, spu_overlay_note_get -> spu_ovl_dump); a tag wait paid mfc_for twice. Image 1's 41 us "commands" are lists, which went the long way (mfc_do_transfer) per element. Not the cause: 64-bit atomics (no library calls), write-tracking faults (0-8 a 600 flips).
- hw53's per-runner job times can't be split by sound on/off ([jobprof]'s 10 s and the A/B's 10 s aren't aligned): work/runner53.py.

**Built (hw55):**

- **The lean channel path** (spu_channels.c spu_lean_wrch, spu_lean_list; spu_wrch_u32 and spu_rdch_u32 try it first): plain GET/PUT, GETL/PUTL lists without stall-and-notify elements, tag updates and tag status reads, with the context's MFC engine kept in the context (lean_eng, checked against the registry's generation), the repeat watchdog per context, the debugging switches read once, and mfc_lean_fits/mfc_lean_put's checks (committed pages by the bitmap; a page not in it goes the long way once and is added). A list's elements are all checked before any moves; a GET onto the list itself, a reserved line in a PUT, stall-and-notify, DMA modes 0/2, an armed tag event: the long way. F360_LEAN_CH=0: off. Logged once: "[spu] the lean channel path (hw55)".
- **"[bench] SPU channel ops"** (the first [spuprof] report): a 64-byte GET, a 4 KB GET, a 64-byte PUT, a tag wait and a list GET of 8 x 64 bytes, each the lean way and the way before, on a context of its own.
- **The sound engine's DMA regions with the issuing code** ("(LR xxxxx)" after each 1 MB region): which routine moves the 2 MB.
- Not done this round: per-draw setup onto the backend worker. The walk (HW2) and the worker (HW3) share one core, and the game side (the main thread waits on SPU jobs ~43% of its time) limits as much as the walk; this round cuts the jobs' per-transfer cost first.
- PC tutorial (work/run/pc55a, F360_DMA_FAST=1): 9,000 flips in 150 s like hw53's run, the lean path on (DMA mode 1), no SPU faults.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 5e5f498647d27f752f6bad5589e9b62326c360c9. Patches regenerated.

**Read first in hw55's log:** "[bench] SPU channel ops" (lean vs before); [spuprof] job image N: DMA ms/us each and the 3E150/3E170 shares against hw54's; [jobprof] image 5's ms a job (hw54 2.18); the sound DMA line's LR per region; level frames a second against hw54's 9-14.

## 2026-12-04: hw53 on the console (new levels, a long run); hw54 staged

The user played longer, new levels included: the RoboKing levels always run slower (more complex); in the King's room clean-up level, the sound-off turns felt nearly 30 frames a second. Logs in work/hw53/console (work/ab53.py splits the A/B by window).

**What hw53's console said:**

- **64 KB pages took:** "[rehost] guest memory in 64 KB pages (hw53): self-test passed; the EBOOT's data yes, the game's heap yes".
- **The sound engine is the game side's biggest tax.** Job time a job, sound on / off (whole run): image 5 2.064 / 1.448 ms, image 1 0.136 / 0.084, image 2 0.313 / 0.204, image 4 0.281 / 0.184, image 7 0.149 / 0.091, image 8 0.456 / 0.294: every SPURS job ~30-40% faster with the sound engine held. Level windows: ~11 -> ~15 frames a second (on/off pairs 11.8/15.8, 10.7/14.2, 12.8/16.9, 9.8/14.2; median off/on 1.11 over all 46 pairs, menus and movies capped near 30 included).
- **Its DMA: 758 MB a 10 s** (147,842 commands, ~5 KB each; hw50 saw 378 MB). The sound engine runs on a hardware thread of its own, so its cost to the others is shared hardware: the L2 (1 MB for all three cores) turned over ~76 times a second by its copies is the likeliest.
- **The inline drain and the sound engine's slot changed little:** image 5 2.064 ms with sound on against hw51's 2.058 lean; the per-call overhead wasn't a big part.

**Built (hw54):** the sound engine's DMA in detail each 10 s ("[spuprof] taskset X DMA: GET n (MB), PUT n (MB); sizes; GETs repeating one of the last 64 (EA, LS address, size); by EA, 1 MB regions"), to say whether its 76 MB a second are reloads that can go; the sound A/B off unless F360_SOUND_AB=1.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 1d758a18407ffe548475e7e5707001f05be6f07b. Patches regenerated.

**Next:** cut the sound engine's traffic (reloads skipped, or its work native: the HLE mixer the user suggested earlier), then the walk's per-draw split for the RoboKing levels.

## 2026-12-04: hw53 staged (replaces unrun hw52)

The user, on hw51's bugs: the item view did show objects in some earlier build (not sure which), so it is a regression; on the RoboKing screen they pressed buttons the whole time and nothing responded, while the game clearly ran. Asked for, before the next test: cut the lifted SPU code's per-call cost, move per-draw setup off the walk onto the backend worker, the game's memory in 64 KB pages, the thread-local lookup out of the sound engine, and an A/B with the sound engine off.

**Built (hw53, with hw52's changes):**

- **A lifted call's drain inline** (spu_context.h spu_drain_call_fast; the lifted code's spu_drain_call is a macro for it outside spu_drain.c, SPU_DRAIN_IMPL): when the context knows its thread's pending-transfer slot (tramp_slot), the slot is empty and the callee came back to the return address, only the depth guard runs. Before, every lifted call called spu_drain_call, which saved 16 registers in an 896-byte frame. Anything else goes to spu_drain_call as before.
- **The sound engine's tasks keep their slot too** (spu_lifted_job.h: both run paths set ctx.tramp_slot on their own thread), so neither its drains nor the inline path look the thread-local up (__emutls_get_address).
- **Guest memory in 64 KB pages** (rehost_xsdk.c): the EBOOT's data (0x004B0000) and the game's heap (0x10000000, 216 MB) reserved with MEM_LARGE_PAGES after a boot self-test on memory of its own; commit_chunk commits a 64 KB page there (no 4 KB fallback), rh_commit rounds out to 64 KB, rh_decommit_lazy rounds in. Failing the test or a range's reservation: 4 KB pages as before. RSX local memory stays in 4 KB pages (write tracking). Logged: "[rehost] guest memory in 64 KB pages (hw53)".
- **The sound engine on/off A/B** (spu_workload.c; g_f360_ab_mode in spu_channels.c): once the first level plays (1800 frames) the mode turns each 10 s report; while "off" each task holds in spu_taskset_wait_signal before its next signal, so the sound engine does no work and the sound stops. "[spuprof] the sound engine on/off these 10 s; so far: frames a s, the walker waiting %" and "[spuprof] job image N by the sound engine on/off". F360_SOUND_AB=0 keeps it on. If the game waits on the sound engine, it stalls in the "off" turns and goes on in the "on" ones.
- **Not done: per-draw setup onto the backend worker.** Most of the walk's per-draw work reads guest memory (textures, indices, vertices, program constants) at the draw's point in the command stream, and the game rewrites those buffers afterwards; moving it means the walk copies what each draw reads and the worker does the rest. That is its own round, verified on the PC before the console.
- PC tutorial (work/run/pc53a, F360_DMA_FAST=1): 150 s to flip 9000, all 18 captures; no DMA rejections, halts, assertions, drain resumes or dispatch restarts.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 cf8e679dba02a4472e29e53694e1fe278a70a8bc. Patches regenerated.

**Read first in hw53's log:** "[rehost] guest memory in 64 KB pages"; the sound A/B line (frames a second on and off, and whether "off" turns stall); [jobprof] image 5's ms a job against hw51's 2.06; "[spuprof] job image 5" 3E/3D buckets; [pad] lines around any stuck screen.

## 2026-12-04: hw51 on the console (two levels, ~15 min); hw52 staged

The user played two levels. Reports: stuck on the RoboKing screen after the second level (could not back out or select); the bottom-left item view shows no objects; the end-of-level screen shows no planet model after the King tosses it up; the Queen movie (QUEEN_01) flickered heavily, unlike the movies before it. Logs in work/hw51/console.

**What hw51's console said:**

- **No crash; the GPU line's fix held** (the watch ran to the end).
- **The DMA A/B (~860 s)**, each job image's time a job by mode: image 5 2.183 ms (mode 0) / 2.058 (lean) / 2.073 (held GETs); image 8 0.500 / 0.463 / 0.469; image 2 0.338 / 0.318 / 0.321; image 7 0.144 / 0.134 / 0.139; image 1 0.130 / 0.127 / 0.128. The lean way saves 5-7%; holding GETs adds nothing (dcbt in 4 KB pages, as [[xsdk-machine-costs]] said).
- **DMA is not image 5's cost:** 197,800 commands a 10 s, 2.3 us each (0.45 s) plus 54 ms in tag waits, ~8% of image 5's ~6 s. Yet hw49-51's block hints put 46% under LS 0x14D8 (a tag wait, two GETs, ~60 other instructions), ~29 us a loop pass. Not explained: hw52 marks the time inside channel calls.
- **The RoboKing screen:** after level 2 the Queen movie played (7.7 s) and closed, the save completed, then the screen ran at ~31 frames a second with the main thread asleep 57% (sys_timer_usleep from 0x36B6B4) and its game code 11%. Not a hang: the game waited for something not found yet. hw52 logs what the game reads from the pads each 10 s.
- **The item view and the planet:** no partial (scissored) clears happened in the whole run, and the GPU's passes are 1280x720 plus the 320x180 / 640x360 blur chain only: the item view's object is drawn into the main target. Not diagnosed yet.
- **xSDK findings check** (the pasted cross-project list, on the hw51 ELF): .text 6.3 MB, 0 far-branch stubs; no libgcc parity/popcount/64-bit divide calls; libm rounding only in cold code; 0 GPR/FPR stack round trips in the hot lifted job functions; duplicate bodies 0.02 MB; unresolved NIDs only at init (0xA121A224, 0x7A0A83C4, 0x698897F8, 0x69793952). Open: 3,109 functions call __emutls_get_address, all 4,631 lifted-SPU sites for g_spu_trampoline_fn; guest main memory in 4 KB pages; no link map kept per build.

**Built (hw52):**

- **Lean DMA by default** on the console (spu_dma_mode_init: mode 1; F360_DMA_FAST=0/2 for the others); the A/B and its turns are over.
- **The jobs' drains without emutls:** spu_context.tramp_slot holds the runner thread's g_spu_trampoline_fn (spurs_job.c sets it around the run); spu_drain_call uses it, so a job's lifted call no longer looks the thread-local up (one __emutls_get_address call each before). Other contexts: as before.
- **Channel-call markers for the sampler:** spu_wrch_u32 / spu_rdch_u32 set pc_hint to 0x3E000 + channel x 16 (writes) or 0x3D000 + channel x 16 (reads) while inside, for contexts with hints (the jobs), so "[spuprof] job image N" splits block 0x14D8's time.
- **[pad] line each 10 s:** reads, reads with data, buttons seen and the port setting, ports 0 and 1.
- PC tutorial (work/run/pc52a, F360_DMA_FAST=1): 150 s to flip 9000, all 18 captures, no DMA rejections, halts or assertions; [pad] lines print (port 0, 313 reads a 10 s).

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 e6e1fe96a116a413d9c6347dc7aaad31856b156a. Patches regenerated.

**Read first in hw52's log:** [jobprof] image 5's ms a job against hw51's 2.06 (lean); "[spuprof] job image 5" for the 3E/3D buckets; [pad] lines around any stuck screen. Next: the item view and planet (draw census of that view), the movie flicker (the movie buffers 0x23B70000.. and write tracking), then the bigger steps: the walk's per-draw work onto the backend worker (idle ~70%), guest memory in 64 KB pages, emutls out of the sound engine's drains.

## 2026-12-03: hw50 crashed twice in level 1 (its own watch line); hw51 staged

The user: two runs crashed during level 1 play at different points, the first to the dashboard, the second frozen on a pixel-noise screen like the one before vulkan4xenon's splash. Both logs were on the USB (f360.prev.log is the first run's). Logs in work/hw50/console.

**The cause: hw50's watch line.** Both runs end with assertion "!window_open()" in xsdk's open_window, called from xsdk_gpu_stats from the watcher (f360_watch.c, the GPU line hw50 added). xsdk_gpu_stats closes and reopens the *calling* thread's command window; on the watcher's thread it took the backend worker's window from under it mid-draw. The first run's worker then asserted in xsdk_gpu_reserve (vulkan4xenon draw_indexed) and the title exited to the dashboard. The second run's exit closed the GPU while the worker was recording ("!recording" in xsdk_gpu_fence, "present.open" in xsdk_present_begin, then "gpu: the GPU didn't finish: 0xC00000B5") and hung on the noise screen. hw49 had no such call, so hw49's load freeze is a separate thing, still unexplained.

**What hw50's level said (100 s of play before the crash):**

- **HUD batching gave nothing:** 73 runs of 73 quads, each run ended by another primitive.
- **The walk asleep 26-32%** in two of three 10 s windows (busy 97% in the third): the game side limits most of the time.
- **The main thread waits for image 5.** [jobprof]: the chain's walker waited at SYNCs 3.3-4.8 s of every 10 s, ~3,100-4,100 SYNCs, ~1 ms each; image 5 (an async single JOB, SPURS_JOB_ASYNC) ran ~2,900-3,200 jobs a 10 s at 2.1-2.3 ms each, ~1 a SYNC. Each ms off image 5 is up to ~26 ms a frame off the main thread.
- **The jobs' hot blocks are their DMA** (hw49's block hints; work/hot51.py lists each):
  - image 5: 46% in LS 0x14D8 (tag wait, then two GETs of 32 and 64 bytes), 16% 0xC84 (float loop)
  - image 1: 70% in 0xA48 (its result PUT, up to 16 KB)
  - image 2: 85% in 0x3D00 (two DMAs and tag waits)
  - image 7: 63% 0x6B0 (a DMA); image 8: 58% 0x1478 (a DMA), 28% 0x1704 (two DMAs, tag wait)
  - image 4: compute (0x3D38 34%, 0x900 28%)
- The DMA path (spu_dma.h mfc_submit, mfc_do_transfer) reaches the copy past ~40 checks of debugging switches, and a GET's copy waits for its source's cache misses at once, where an SPU's DMA runs beside its code.

**Built (hw51):**

- **The watch's GPU line from a snapshot** the backend worker takes at each present (f360_watch_gpu_tick, called at the end of rsx_vulkan_backend.c vk_eng_present); the watcher only reads it. The line says which present it is from.
- **DMA modes, an A/B in one run** (spu_dma.h mfc_lean_cmd; spu_channels.c spu_dma_mode_init; F360_DMA_FAST=0/1/2):
  - mode 0: the long way, as before
  - mode 1: a plain GET or PUT (GET/GETB/GETF, PUT/PUTB/PUTF, no class IDs) that no debugging switch, watch or probe looks at is copied straight, with the long way's checks: sizes and alignment, local store bounds, committed memory, reserved lines (a reserved line in a PUT's span: the long way), the overlay note and the PUT hook, the repeat watchdog (from the 64th identical transfer in a row: the long way)
  - mode 2: as 1, and inside a SPURS job (spurs_job.c sets ctx->dma_defer) a GET of up to 4 KB is held, its source lines touched ahead (dcbt), and copied at the job's next tag wait, channel read, other channel write or end (spu_dma_job_end); a PUT, a GET not held, or the 17th held lands the held ones first, in order
  - Any of the long way's debugging switches set: mode 0 throughout.
  - The console: mode 0 until the first level plays (1800 frames), then modes 1, 2, 0 in turns of 10 s (spu_workload.c, at each [spuprof] report).
- **New lines:** "[spuprof] job image N: DMA ... commands, MB, ms issuing them (us each); tag waits, ms" each 10 s; "[spuprof] DMA mode N these 10 s ...; so far: mode k s, frames a s, the chain's walker waiting %" (cellSpurs.c g_jw_wait_by_mode); "[spuprof] job image N by DMA mode, so far: mode k jobs, ms a job".
- **HUD batching off** unless F360_HUD_BATCH=1.
- PC tutorial with F360_DMA_FAST=2 throughout (work/run/pc51d): 150 s to flip 9000, all six captures (loading screens there), no DMA rejections, halts or assertions in the logs.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 ccfd1e2c1fa843422ac7f35b1816fcf4d4de2330 (8,425,472 bytes). Patches 0003, 0005, 0006 and 0007 regenerated (0003 had missed cellSpurs.c's changes since hw41; all ten reverse-apply, 84 files).

**Read first in hw51's log:** the "DMA mode" line's frames a second and walker waiting by mode; "by DMA mode" for images 5, 1, 2, 7, 8; each image's DMA us a command. Then make the winning mode the default and go after what is left of image 5.

## 2026-12-03: hw49 froze the console at the level's first frame; hw50 staged

The user: "It froze after the loading screen, before the level loaded." It had happened once or twice before in recent rounds; each time a reboot and a second try got past it, which overwrote the log. This time the console was powered off as it was. Logs in work/hw49/console.

**What the files say:**

- **The whole console stopped, not just the game.** The watch ring's last record is #289 at 59.8 s; its next was due 200 ms later.
  - At #289 everything was going: every hardware thread's pulses, the flips (1825), the mixer and audio, the log's flushes.
  - The log reaches the same moment: the flips-1800 report, the probe at frame 1809, then the level's set-up.
  - The watcher (hardware thread 5, raised priority) stopped with the rest. f360_watch.c's rule: both stopping means the console stopped.
- **Where:** the level's first frame, at the same steps as hw48's run, which went on:
  - "Mode::Framework::loop() find memory leaks!!"
  - SetTile 3-7 (the level's tiled targets)
  - the first image-1 jobs ([rwh] #1-#12)
  - "[rsx engine] surface 0:0x016B0000 1280x720 fmt 3"
  - hw48 next made the second surface (0x033F0000) and went on; hw49 stopped before it.
- **Not found:** the cause. Earlier load freezes in NOTES: hw17 ("froze while loading twice, at different points"), hw25, hw32 (the log's lock: fixed by the ring in hw33). A stop of the whole console within 200 ms points at something below the title: a GPU hang (a hung GPU can stall the bus and with it every hardware thread), or the kernel.
- **hw49's job-list A/B** had turned to "leave the workers" at its first turn, ~5 s before the stop, as the level's per-frame job lists began. Nothing found makes that stop the console, but it was the one difference on that path.

**Built (hw50):** hw49's changes, and:

- **The watch's records doubled to 2 KB** (hw49's 1 KB cut the thread list short), each with:
  - the GPU's progress (xsdk_gpu_stats): swaps, the last swap's fence and the one landed, kicks, dwords, the ring's waits. A fence standing while swaps go on would be the GPU stopping.
  - the renderer: where the walk's thread and the backend's worker are ([where] names), the backend queue's head and tail, the frame count, a held HUD run, write tracking's kernel writes and waits
  - each job runner's image and block (pc_hint) and link register; the sound engine task's state and link register
  - whether the list walker takes jobs
- **Write tracking closes a race with the kernel's file reads.** A page the kernel was about to write (rsx_wt_unprotect_range, before a file read into local memory) is not protected again for 64 frames. Before, the walk could protect it again while the loader's read into it was still running, so the kernel's copy met an inaccessible page. The level's load reads into local memory while the loading screen's textures are checked. The count of refusals is in the watch line.
- **The band A/B is off** (F360_BAND_AB=1 for it): hw47 answered it, and the forced bands are vulkan4xenon's measuring path, not its tested one.
- **The list walker's A/B begins only after 2,400 frames** (the first level's play): a load runs the walker as hw48 did.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 bac473727ac5f4b2262737dd5c9e8b3d2373bb4c (8,417,280 bytes). Patches 0006 and 0007 regenerated, 84 of 84 files.

**If it freezes again:** power off without a second try, and bring f360_watch.txt and f360.log. The last records then say what the GPU, the renderer and the jobs were doing.

## 2026-12-03: hw48 on the console; hw49 staged

Logs in work/hw48/console (the opening movie, menus, level 1 to ~3,700 flips). f360.prev.log on the USB is hw47's.

**What hw48's console said:**

- **Trusted write tracking:** 0 changes missed; ~95% of the level's texture checks skipped (139,000 of 146,000 a 600 flips). The textures part per draw fell 10.4 -> 6.5-7.4 us.
- **The walk:**
  - 75-78 us a draw (hw45: 87.7)
  - frames 80-87 ms at 820-1,035 draws (hw45: ~85 at ~880)
  - asleep ~20% of the time: waiting for the game's commands
- **The game side now limits as much as the walk.** t1 a frame: ~20 ms of game code, ~18 ms running jobs itself, ~33 ms waiting for the job workers, ~8 ms in its flip waits.
  - Job work: ~13.5 s every 10 s.
  - The per-frame images (1, 2, 7, 8): ~43 ms of work a frame.
  - The time-driven images (4, 5, 9): ~0.83 of a hardware thread, whatever the frame rate.
  - Runner 1 (on hardware thread 0 with t1) ran the per-frame jobs 2-4x slower than the other runners.
- **The probe: fp 8715de12 is the HUD**, a glyph or icon a draw:
  - 6 vertices, alpha blended (0x302/0x303), no depth test
  - textures 8x32 to 576x576, format 0xA7
  - stride 24 (position float3, colour, texcoord)
  - each quad in a vertex block of its own
  - consecutive quads differ only in vertex constant c[3]
  - its vertex program: pos = c0 x + c1 y + c2 z + c3 w, straight to o[0]
  - 93 of 102 straight after another
- **[spuprof] job images:**
  - image 5: 96% under the call at LS 0x147C -> function 0xB68 -> 0xB78 (work/spu_jobs/lifted/kfjob_00547200)
  - image 4: spread over calls at 0x4450, 0x0940, 0x44F0, 0x44A0, 0x44C0
  - images 1, 2, 7, 8: inside their main function (LR 0x500), so the link register can't split them

**Built (hw49):**

- **HUD quads drawn as one** (rsx_draw_engine.c hud_begin, hud_try_append, hud_flush; rsx_be_thread.c g_rsx_be_pre_hook).
  - A HUD-shaped draw's backend call is held: triangles from one array range, 3-12 vertices, one native stream, and a vertex program of the form pos = c[B] x + c[B+1] y + c[B+2] z + c[B+3] w straight to o[0] (checked once a program in its decompiled text).
  - A next draw is appended at the top of sink_end_body when it has the same vertex count, no state register moved, every constant but c[B+3] the same, the fragment program's bytes, the texture addresses and the stream's layout the same. Its positions are moved by d, solving [c B, c B+1, c B+2] d = (c'[B+3] - c[B+3]) w (all four rows checked).
  - The run is drawn before any call reaches the backend proxy's queue or waits on it, before a draw that doesn't match is set up, and at the present.
  - F360_HUD_BATCH=0: each drawn alone.
  - PC tutorial: both HUD vertex programs pass the form check, but its HUD quads seldom come back to back (runs of 1). The captures differ from hw46's only in the animated places; the text is the same.
- **SPU jobs lifted with block hints** (spu_lifter.py SPU_LIFT_PC_HINTS=1, spu_context.pc_hint, SPU_PC_HINT). Each lifted function's start and each label stores its local-store address. The sampler counts that for the jobs ("[spuprof] job image N: ... by the block entered last"). work/spu_jobs was relifted with SPU_LIFT_PC_HINTS=1 (the copy without, work/spu_jobs_before_hw49); its code is the same but for the hints. **A relift without SPU_LIFT_PC_HINTS=1 drops them.**
- **The list walker's share, an A/B in one run** (cellSpurs.c, SPURS_JOB_WALKER). On the console the walker (t1) takes a list's jobs in one 10 s and leaves them all to the workers in the next. [jobprof]'s walker line says which ("it took / left the workers a list's jobs these 10 s"). SPURS_JOB_WALKER=1: always takes (as before); 0: never.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 cc2cac726f552015118a36142e41ccfbe4eb6514 (8,417,280 bytes). Patches 0006 and 0007 regenerated, 84 of 84 files.

**Read first in hw49's log:**

- "HUD quads drawn as one": quads a run, and what ended the runs
- "[spuprof] job image N ... block entered last": the hot blocks of images 1, 2, 4, 5, 7, 8
- [jobprof] by 10 s, walker "took" against "left the workers": the waits at SYNC and list ends, and each runner's average
- frame times, and the walk's asleep share

## 2026-12-02: hw47 on the console; hw48 staged

Logs in work/hw47/console (the opening movie, menus, level 1 to ~3,900 flips). f360.prev.log on the USB is hw45's (hw46 was not run).

**What hw47's console said:**

- **Write tracking by inaccessible pages works.** The self-test chose it, over RSX local memory.
  - Level, a 600 flips: 99% of ~150,000 texture checks found their pages unwritten; 0 of ~142,000 hashed anyway found a change; 0 faults.
  - Menus (flips 1200): 1 change missed of 9,888, with 4,944 write faults (the game writing local memory).
  - Checking cost 0.75 s of protect calls a 600 flips; with the page loops, the textures part rose 5.5 -> 8.9 s.
- **The census, level 1** (16 frames apart, ~1.3 s at 12 fps): 762-818 draws a frame, all native. 81-86% come from the same ranges, 71-79% with the same bytes, but only 8-12% with the same state too (likely texture handles re-made after low-memory releases). 2.1-2.8 of 2.5-3.3 MB a frame are unchanged.
- **One fragment program, 8715de12, draws 50-200 draws a frame of 6 vertices or fewer** (up to a quarter of the frame's draws).
- **Passes past eDRAM:** a third band adds 0.04-0.4 ms a pass (#0 10.70 against 10.66, #6 9.21 against 8.82). Fitting eDRAM would save under 1 ms a frame; the two-target passes are pixel-limited.
- **hw46's changes, first on the console:**
  - Time outside draws per draw: 33.5 -> 25 us (plain runs one after another: 91% of runs).
  - Finding the fragment program: 5.7 -> 3.3 us a find.
  - The check mode's cost cancelled them: flips 3600, 85 ms a flip at 822 draws (hw45: ~85 at ~880).
- **The game side is near the limit:**
  - The walk's thread was asleep 16.6% of the time (hw45: 7.2%), waiting for the game's commands.
  - t1 ran ~27% game code (~23 ms a frame) and spent most of the rest waiting on its job chain (4.2 s a 10 s at SYNCs).
  - [jobprof]: ~12.9 s of job work a 10 s (image 5: 5.3 s, image 4: 2.9 s, image 1: 2.6 s).

**Built (hw48):**

- **Write tracking trusted once settled** (rsx_draw_engine.c). With inaccessible pages, a texture's check is skipped when the tracker finds its pages unwritten, it has settled (8 frames since its bytes last changed or its pages were found written), and it isn't its turn to be checked anyway (one frame in 64, by its slot). A miss is logged ("write tracking missed a change", 8 at most).
  - F360_WT_TRUST=0 checks them all (hw47's mode).
  - PC (F360_WT_NOACCESS=1): 98% unwritten, ~96% skipped, 0 missed, ~1,200 protect calls a 600 flips.
- **The tiny-draw probe** (prb_draw). At each census report, the busiest program with 4+ draws a frame of 6 vertices or fewer, not probed yet, is picked (4 at most). On the next sampled frame every draw with it is recorded: vertices, target, first texture, blend, depth, stream place and first vertex, and how its constants differ from the one before. The frame's end prints the sums and records, and the fragment and vertex programs' source.
- **SPURS jobs sampled by image** (spu_workload.c f360_spu_job_running, spurs_job.c). Each worker publishes its running job; the 1 ms sampler counts the job's link register by image: "[spuprof] job image N: ... by the last call's return address".

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 1272f4faf90ed558b811031c72a70523837d373b (8,388,608 bytes). Patches 0006 and 0007 regenerated, 84 of 84 files.

**Read first in hw48's log:**

- "write tracking by inaccessible pages, trusted once settled", and any "missed a change"; the textures part against hw45's 5.5 s
- "[rsx probe] fp 8715de12..." and its source
- "[spuprof] job image 5/4/1"
- frame times against hw45 (~85 ms at ~880 draws)

## 2026-11-29: hw47 staged (checks for the next big changes; replaces unrun hw46)

The user asked for checks on three things before any big change: how many draws repeat (for translating each draw once and keeping it on the GPU), write tracking by inaccessible pages, and the passes past eDRAM. hw46 was not run; hw47 carries its changes.

**Built (hw47):**

- **The draw census** (rsx_draw_engine.c cen_draw). Every 16th frame with draws, each native draw's vertex streams and indices are hashed: where they lie, what they hold, and the draw's state. Each draw is looked up in the census of the frame sampled before. Draws of 6 vertices or fewer are counted by fragment program and target, which names the screen effects' programs (and the HUD's quads).
  - PC tutorial, consecutive drawn frames (F360_CENSUS=2): 807-834 draws a frame, all native. 90-95% draw the same bytes from the same ranges as the frame before, and 84-93% have the same state too. ~7.0 of 7.1 MB of vertex and index bytes a frame are unchanged.
  - 16 flips apart: 98-100% from the same ranges, 95-98% the same bytes.
  - The PC draws every other flip (each game frame presented twice), so a sampled frame with no draws passes the sample on.
- **Write tracking by inaccessible pages, checking only** (rehost_xsdk.c, rsx_draw_engine.c). On the console, read-only pages fail the self-test and PAGE_NOACCESS passes, so tracking now takes PAGE_NOACCESS. It covers RSX local memory only (0x20000000-0x2DA00000): the PS3's Cell reads local memory slowly, so the game hardly reads it, and no kernel call takes a buffer from it.
  - A texture's pages are protected after its bytes are read and uploaded.
  - The engine's own reads of protected pages "peek": the pages are made accessible and protected again, not marked written. So a check doesn't end the tracking it checks, and a neighbour's read doesn't end a texture's.
  - The fault handler passes reads through as well as writes (rsx_wt_fault_rw).
  - Every check still hashes, and the line counts what trusting the tracker would have skipped and any change it missed. The kept index runs and the streams read in place stay off: their reads come after the protect.
  - PC with F360_WT_NOACCESS=1: 98% of texture checks would have been skipped; 0 of ~16,000-18,000 verified checks a 600 flips found a change; 0 faults; ~32,000 protect calls a 600 flips.
  - Expected console cost of checking: two protect calls (~5 us each) a would-skip check, ~2-3 ms a frame. F360_WT_TRUST=1 would skip instead (not on the console yet).
- **The passes past eDRAM** (tools/xsdk/patches-v4x/0002, rsx_vulkan_backend.c vk_band_ab). hw45's log already says vulkan4xenon draws ~2.1 passes a present past eDRAM, in bands. These are the 1280x720 passes into two colour targets with depth: 2,160 tiles against eDRAM's 2,048. Each band runs all the pass's draws again.
  - On every other present, those framebuffers are made in three bands instead of two (v4x_force_bands_now, set while vkCreateFramebuffer runs). They are kept under a key of their own and timed apart in the pass trace ("3 bands").
  - The third band's cost is one more run of the pass's draws and resolves: about what fitting eDRAM would save.
  - F360_BAND_AB=0: off. GPU only; the frame is limited by the walk, so it shouldn't change the frame rate.
- **The screen effects:** hw45's trace has single-draw 1280x720 passes at 2-3.5 ms of GPU each, a 640x360 and 320x180 chain, and a depth-to-colour copy: ~7-8 ms of ~35 ms of GPU a frame. The census's short-draw list names their fragment programs; the PC tutorial's: adf19b35 (1280x720, ~22 a frame: the HUD?), 9f69a351 (6), e61f6aa1 (3), 6937ecdb (640x360 and 320x180), 27e58207, 911dc843 (640x360), 5967cfd6, 578ae7d7, 68de36e2, 4e96905a (1280x720, one each).

**Checked:** PC pc47c (census every 2 frames) and pc47d (F360_WT_NOACCESS=1), hidden and muted, logs only. hw46's flip-clocked captures had shown only fade-timing noise, so no capture A/B this round.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 8ee254296542fa470ce2196f63c9a9cf40f3c456 (8,380,416 bytes). Patches 0006 and 0007 regenerated, 84 of 84 files. The new vulkan4xenon patch is tools/xsdk/patches-v4x/0002.

**Test:** the opening movie, the menus, level 1 for 2-3 minutes in the default look, then the same level a while in Classic mode (if it's reachable) for the effects' share.

**Read first in hw47's log:**

- "[wt] self-test: ... inaccessible pages passed" and "write tracking by inaccessible pages": would-skip %, changes missed (must be 0), faults, protect time
- "draw census": the level's repeats
- "draws of 6 vertices or fewer": the effect programs; and the pass trace's "3 bands" entries against the two-band ones
- "plain runs one after another" and "fragment programs by their slots" (hw46's changes, first time on the console)

## 2026-11-29: hw45 on the console; hw46 staged

Logs in work/hw45/console (the opening movie, menus, level 1 to ~260 s). f360.prev.log on the USB is hw44's.

**What the console said:**

- **PAGE_NOACCESS faults.** The new variant passed: the protect took 5.0 us, the page read back as 0x1 (both queries), and the write faulted once and went through after the handler made the page writable again (36.1 us for the round trip). The five read-only variants failed again as in hw44 (0x1002, no fault). Write tracking stays off, because the engine's variant is the read-only one.
  - So tracking is possible on the console, but any access faults, reads included. The engine's caches read a range after protecting it, so they would fault on their own reads; they need reading before protecting, and pages shared between entries need care (see "Next").
- **surface_view waits: 2,100 -> 56-318 a 600 flips** (the memo kept across drains). The memo was emptied 15-83 times a 600 flips (by texture_release and the outside drain).
  - The queue waits that remain, a 600 flips: texture_create 396-653 (65-463 ms), depth_as_color ~570 (~105 ms), texture_release 7-12 (20-118 ms).
- **Level frames about as hw44:**
  - flips 3600: 68.3 ms at 691 draws
  - flips 4200: 84.8 ms at 884 draws (hw44 flips 3600: 85.8 ms at 947)
  - flips 4800: 79.0 ms at 696 draws
  - The walk 80-91% busy; the worker idle ~68%.
- **Textures:** free 28-45 MB in the level. Low-memory releases 487-577 a 600 flips (27-30 MB), 338-448 of them made again (0.17-0.67 s), and each new texture empties the queue (texture_create above).
- **New lines (flips 4200):**
  - the fragment program found and its constants collected: 3.03 s of the program's inputs' 3.75 s (530,157 finds, 663 bytes each: 5.7 us a find; the PC takes 0.12 us)
  - the texture checks' full hashes: 1.54 s of 2.83 s
  - plain runs: 25.1 M runs, 28.3 M words (1.1 a run), 3.5 M of them a new value: ~47 headers a draw
- **[where] (the walk's thread):** plain runs 11.4%, program inputs 7.8%, the header's decode 7.6%, binds queued 7.4%, asleep 7.2%, the index scan 5.8%, texture binds 5.4%, pipeline 4.2%, texture hashes 3.8%, constant runs 3.3%, word by word 3.1%, constants 3.0%, the header's bookkeeping 2.6%. The loop and plain runs together: ~25%.

**Built (hw46):**

- **Plain runs taken one after another** (rsx_dispatch.c rsx_dispatch_plain_follow). After the walk's loop takes a plain run, the headers that follow are read straight from the FIFO's IO page and taken in one call while each is a 1-64 word method header on subchannel 0 or 1 whose methods are all plain, short of put and the page's end. The epochs and hashes stay in locals across the runs. The first header it doesn't take goes back to the loop.
  - PC tutorial, a 600 flips: 10.7 M of 11.8 M plain runs taken this way, ~10.5 a call; the call stops at an effect (51%), a NOP or return (25%), another subchannel (24%). The walk's time outside draws 0.6-0.7 -> 0.4 s.
  - F360_HW35_OFF 536870912: every run through the loop again.
  - [where] tag "plain runs, one after another".
- **The fragment program compared by its slots** (rsx_fp_decompiler.c rsx_fp_constant_slots, rsx_fp_same_structure_slots). Each kept copy's constant slots are worked out once; at the draw the other slots are compared 16 bytes at a time and the constants copied, with no instruction decoded. The constant check (finite, within +-3.0e38) works on the bits, with no float register (on the console a load-hit-store a word).
  - F360_FP_VERIFY=1 checks each compare against the decoding one: PC tutorial 0 of ~250,000 differ a 600 flips.
  - The tile table's search for the program's range (a shared lock, for a program in main memory) only after a tile binding changes (rsx_tiling_gen).
  - F360_HW35_OFF 1073741824: decoded as before, the tiles searched at each find.
- **Profiling:** slots and constants a find, programs in main memory, the follow loop's headers, calls and stops.

**Checked:**

- PC runs pc46a (F360_FP_VERIFY=1), pc46b and pc46d (both changes off), pc46c (on), hidden and muted, flip-clocked captures at 6000-8500.
- Not checked: the console.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 8718d467cea1e177b2aac502fd7e5022be2497f3 (8,376,320 bytes). Patches 0006 and 0007 regenerated (the old ones in work/*-before-hw46.patch); all ten reverse-apply, 84 of 84 files.

**Read first in hw46's log:**

- "plain runs one after another": how many of the runs, and the walk's [where] shares for plain runs, the loop and "plain runs, one after another" against hw45's ~25%
- "fragment programs by their slots", and "the fragment program found" time against hw45's 3.03 s (5.7 us a find)
- frame times against hw45 (~85 ms at ~880 draws)

**Next:**

- Write tracking by PAGE_NOACCESS. Read a range before protecting it, and keep state per page so one entry's read can't end another's: per-page hashes for textures, a shadow copy for index runs. The streams read in place stay off, because the worker would fault on its own reads.
- texture_create without a queue wait (handles the proxy gives out ahead).

## 2026-11-29: hw44 on the console; hw45 staged

Logs in work/hw44/console (the opening movie, menus, level 1 to ~210 s). f360.prev.log on the USB is hw43f's.

**What the console said:**

- **Write tracking can't work by read-only pages.** In all five variants the kernel recorded the protection (read back as 0x1002 by NtQueryVirtualMemory and by MmQueryAddressProtect), and the write went through with no fault: 0.3 us, or 0.6 from another core. The variants were the engine's own way, a page never touched before the protect, a 1 ms sleep before the write, the write from another core, and a 64 KB page.
- **Free memory in the level: 35-44 MB** (hw43f: 20-33). The smaller rings gave back their 15 MB.
- **Level frames:**
  - flips 3000: 84.2 ms at 876 draws, 53.8 us a draw
  - flips 3600: 85.8 ms at 947 draws, 52.1 us a draw
  - hw43f: 79.7 ms at 817 draws, 54.9 us a draw
  - hw40b: ~102 ms at ~940 draws
- **Textures:** 2.83 s of checks a 600 flips; uploads fell from 1.03 s to 0.39 s.
  - Low-memory releases: 738 at flips 3000, of which 428 were made again; 325 at flips 3600, of which 267.
  - Each re-made texture's texture_create empties the queue: 565 waits and 443 ms at flips 3000.
- **The waits for the queue to empty, by the call that asked** (a 600 flips): surface_view still waited the most.
  - flips 3000: 2125 waits, 1172 ms, with 1712 answered from the memo
  - flips 3600: 2012 waits, 307 ms, with 1892 from the memo
  - Next: texture_create 565 and 258; depth_as_color ~0.8 a flip, at only 16-20 ms.
- **The [where] split, whole for the first time:**
  - FIFO and register work: plain runs 12.8%, the header's decode 7.7%, constant runs 4.1%, the header's bookkeeping 2.3%, word by word 2.2%, the FIFO word's read 0.8%
  - Draws: program inputs 8.2%, binds queued 6.6%, texture binds 6.3%, the index scan 5.4%, pipeline 4.3%
  - Asleep: 4.9%
  - The worker is idle 67-69% of the time.
- **[spuprof] DMA back to hw40b's:** 1.3-1.7 ms a MB.
- **3D words one at a time:** BEGIN_END (0x1808) ~1.1 M and 0x1824 0.7-1.0 M a 600 flips; the rest is the vertex program's upload (0x0B80-).

**Built (hw45):**

- **Surface views kept across drains that can't end them.** hw44 emptied the memo at every drain.
  - The backend frees a colour object, and its views with it, only in a release (texture, target, depth target) or at init or shutdown.
  - depth_as_color, depth_snapshot and color_snapshot free only an object they made in the same call and are failing to return, or an old depth snapshot (a texture, with no views).
  - So drains for those, and for creates, uploads, pipelines, readbacks and direct draws, keep the memo (drain_keep). The releases, init, shutdown, submit_and_wait and the outside drain still empty it.
  - PC tutorial, a 600 flips: surface_view waits 17 (hw44's memo: 842; none: 1662). The memo was emptied 4 times, and 2976 views came from it.
  - Flip-clocked A/B (pc45e against pc45f, the keep off): the same scenes at flips 6000-8500. They differ by 900-5400 px, all in animated places (the hint icon's swirl, the figures along the top, the rolling katamari).
  - F360_HW35_OFF 134217728 empties the memo at every drain again.
- **The low-memory texture rule releases the longest-idle textures first, and only enough to get back to 44 MB** (their guest spans as the estimate). hw44 released every texture idle 30 frames each 32 frames.
  - Released entries stay as dead slots, as the emergency path's do.
  - F360_HW35_OFF 268435456 restores hw44's rule.
- **The write-tracking self-test adds a PAGE_NOACCESS variant.** The page is made read-write again before anything reads it, and the fault handler's test path takes reads as well as writes.
- **Profiling:**
  - New: the fragment program's part of the program's inputs, with times and bytes each.
  - New: the full hashes' part of the texture checks.
  - New: plain runs, with words a run and words that stored a new value. PC tutorial: 1.2 words a run, 18% of words a new value, so the plain-run share is per-header cost.
  - New: the surface-view misses split into new views and views asked again after the memo was emptied, with how many times it was emptied.

**Checked:**

- be_thread35_test on x86 and the big-endian host: 16,135 asked, 15,410 sent to the backend, 0 wrong; events equal and in order.
- PC runs pc45a-f, hidden and muted.
- Not checked: the console.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 f04d56c53300e7981e49f7ea532100d7d6389edf (8,364,032 bytes). Patch 0007 regenerated (the old one in work/*-before-hw45.patch); all ten reverse-apply, 84 of 84 files.

**Read first in hw45's log:**

- "the memo emptied", and the surface_view and depth_as_color waits
- "texture uploads:" (made again after being given back for memory) and [beat] free MB
- the PAGE_NOACCESS variant
- "the fragment program found": its time against the program's inputs (7 us a draw)
- "plain runs": words a run on the console

## 2026-11-29: hw43f on the console (and its -O3 twin); hw44 staged

hw43f was the first console run since hw40b: hw41 through hw43e never ran on hardware, so it carried all of them.
Logs in work/hw43f/console (f360.log: -O2, f360_o3.log: -O3; the opening movie, menus, level 1 to ~180 s).

**What the console said:**

- **Level 1:** ~80 ms a flip at ~817 draws (flips 3000: 47.8 s for 600), against hw40b's ~91 ms at 855.
  - A draw: 54.9 us against hw40b's 58.3.
  - Program and pipeline: 10.3 → 4.3 us a draw.
  - "The program's inputs" rose 2.4 → 6.5 us. That is hw41's fragment program compare and collect, moved there from the pipeline part; the two parts together went 12.7 → 10.8 us.
  - Outside the draws: 25 ms a flip (0.32 us a method).
  - The walk takes 87.7% of the time. It is asleep 6-13% of it, waiting for the game's commands.
- **Write tracking is off on the console.** "[wt] self-test FAILED": the protect call succeeded (8.4 us), but the write after it took 0.6 us and did not fault. Three features therefore fell back: hw42's texture checks, hw43's kept index runs and hw43d's in-place vertex streams.
  - The texture checks hashed 905 MB a 600 flips (2.8 s).
  - Vertices were copied into the queue: 1.3 GB, 0.96 s.
- **hw43's report lines never printed.** The lines for index runs, fetch plans, primitives and word-by-word methods sat inside the write-tracking block.
- **The [where] lines were cut at 510 characters** (xsdk_log_write's limit). The loop's split shows only in part: the header's decode 7.1-7.5%, its bookkeeping 3.3-3.5%, the word's read under ~2.2%.
- **The heap in 64 KB pages works.** In the [bench] heap column, a dependent load went 316 → 199.5 ns, and a load with dcbt ahead 246.6 → 38.7 ns. The 4 MB memcpy went 1056 → 1597 MB/s.
- **16-bit indices** are in use: 485,636 of 490,120 draws.
- **-O3 shows no gain**, so -O2 stays.
  - A draw: 55.5-56.3 us at -O3, 54.9-57.7 at -O2.
  - A method outside draws: 0.35 us at -O3, 0.32 at -O2.
  - Header decode: 0.092 us at -O3, 0.084 at -O2.
- **hw43f's SPU DMA copy was slower.** [spuprof] in the level: 2.3-2.6 ms a MB, against hw40b's 1.4-1.7; in the menus 1.5 against 0.9.
- **The walk waited for the queue to empty** 4362 times a 600 flips, 1176 ms in all (hw40b: 4595 times, 539 ms).
- **Free memory sat at 20-33 MB** in the level. Under 40 MB, every texture idle for 30 frames is given back every 32 frames: 1055 releases so far. Uploads came to 814 a 600 flips, 2.58 s.
- **The batch rings were mostly unused.** A batch's most was vertices 4.3 MB of 8 and indices 0.3 MB of 4, across three slots.

**Built (hw44):**

- **DMA copy taken out.** spu_dma.h is back to memcpy and runtime/spu/spu_dma_copy.h is deleted.
- **Smaller batch rings: 6 MB of vertices and 1 MB of indices a slot** (were 8 + 4). That gives the three slots' 15 MB back to free memory, so the low-memory texture rule should fire less often, with fewer re-uploads and fewer queue drains.
  - A draw bigger than a ring goes unbatched, and a fuller ring ends the batch early.
  - F360_HW35_OFF 33554432 restores the hw34 sizes.
- **Surface views kept in the queue's proxy.** The backend's surface_view is a cached view lookup: no GPU work, and the view lives until its target's release, which drains.
  - A repeat (surface, remap, format) is answered without a drain. The memo is forgotten at every other drain.
  - PC tutorial (pc44b against pc44c, memo off): surface_view drains 857 against 1657 a 600 flips, with 1177 answered from the memo.
  - Level captures 4700 and 4800 match the memo-less build (pc44a) pixel for pixel.
  - F360_HW35_OFF 67108864 turns it off.
- **Reports:**
  - hw43's lines now print whether write tracking is on or off.
  - [where] lines are split before 440 characters, continuing in "[where] ..., more:" lines.
  - New: "the waits for the queue to empty, by the call that asked", with the views given without a drain.
  - New: "texture uploads": contents changed, new, made again after being given back for memory or when idle, and the MB given back for memory.
- **The write-tracking self-test runs as variants**, each logged before it runs and with what it found. It records the protection read back (NtQueryVirtualMemory, MmQueryAddressProtect) and the write's faults. The variants:
  - as the engine protects (decides on or off, as before)
  - a page never touched before the protect
  - a 1 ms sleep between the protect and the write
  - the write from another core
  - a 64 KB page

  A store that keeps faulting, or whose page can't be made writable, is stepped over, so no variant can end the title.

**Checked:**

- work/vmx/be_thread35_test (x86 and the big-endian host) now covers the surface views. A release ends a surface's views in the mock. Results: 16,135 asked, 15,839 sent to the backend, 0 wrong; events equal; no direct call ahead of its queue.
- PC runs pc44a/b/c on the tutorial: hidden, muted, rendering as before.
- Not checked: the console.

**Staged:** E:\Apps\forever360\f360.xex, SHA-1 f68cc60e877dd49e54880b5ab3e832f3e2df3f50 (8,364,032 bytes), replacing the run hw43f. f360_o3.xex is removed from the USB; its copy is in work/hw43f_o3. Patches 0006 and 0007 are regenerated by work/regen_patches.sh (the old ones in work/*-before-hw44.patch); all ten reverse-apply, 84 of 84 files.

**Read first in hw44's log:**

- the "[wt] self-test" variants
- "the waits for the queue to empty, by the call that asked"
- "texture uploads:"
- free memory in [beat], against 20-33 MB
- the [where] loop split, now whole
- [spuprof] DMA ms a MB, expected back near hw40b's
- "index runs kept" and "fetch plans kept"

## 2026-11-29: the build flags built: an -O3 XEX beside hw43f; LTO not available

The by-area list left -O3 and link-time inlining for a later console A/B. Both are now tried.

- **-O3 on the FIFO walk's files** (console/CMakeLists.txt F360_HOT_O3=ON, passed by build_console.sh's environment:
  cellGcmSys.c, rsx_dispatch.c, rsx_draw_engine.c, rsx_be_thread.c, rsx_vertex_compact.c): built and staged beside
  hw43f as E:\Apps\forever360\f360_o3.xex, SHA-1 3bc0742472afd2302012fa5c000848ac115a5df1 (8,409,088 bytes; hw43f is
  8,359,936). The walk's function (cellGcm_rsx_process_fifo) is 6,054 instructions against -O2's 4,678 (+29%): more
  inlined and unrolled, and more code for the 32 KB instruction cache of an in-order core, so which is faster is the
  console's to say. Same everything else (hw43f with this one option). The default stays -O2: rebuilt after, hw43f's
  SHA-1 again (the build is reproducible).
- **Link-time optimisation**: the xsdk toolchain compiles -flto objects (lto1 is there) but has no linker plugin
  (liblto_plugin.so not found; a -flto relocatable link leaves the slim LTO stubs). A whole-program build would have to
  go through fat objects and -fno-use-linker-plugin inside xsdk's own link and XEX steps; not attempted. Not available.

**For the console:** f360.xex (hw43f, -O2) is the test build; f360_o3.xex is the same with -O3 walk files, for a
second run of the same route if there is time: the walk's [where] shares and the flips a second say which to keep.

## 2026-11-29: the round's candidates by area, apart from the profile (hw43f staged)

hw43-hw43f's lists came from the console profile's categories. This one goes by the port's parts and the kinds of
speed-up each could take, whether or not the profile names it, with where each stands.

| Area | Kind of speed-up | Where it stands |
|---|---|---|
| Build | optimisation level, CPU tuning | `-O2 -mcpu=cell` (the PPU's in-order scheduling, the Xenon's pipeline); `-fno-branch-count-reg` is the GCC 15 doloop fix; `-fno-strict-aliasing -fwrapv` needed by the ported code. `-O3` and link-time inlining (the decode loop's calls across cellGcmSys.c, rsx_draw_engine.c, rsx_dispatch.c) only measurable on hardware: a console A/B against hw43f's numbers, next round |
| Build | profiling's own cost | kept on purpose (each round ships profiling): RSX_WHERE stores, one header in 8 timed, one draw in 4 timed, the 1-2 ms samplers |
| Memory | page size | heap in 64 KB pages (hw43), SPU contexts (hw42), the queue (hw36); guest memory can't (identity-mapped in the 4 KB range) |
| Memory | prefetch | FIFO 512 bytes ahead (hw36), the queue's vertex lines (hw36), the SPU DMA copy (hw43f) |
| Memory | copies avoided | vertex data in place (hw43d), strips as strips (hw43c), 16-bit indices (hw43d), BE FIFO words in place (hw41), constants' dirty range (hw26) |
| Caching | results kept across draws | render state (hw32), pipeline keys by epoch (hw37), across textures (hw42), by value (hw43c), texture units (hw32, 4 ways hw43b), fetch plan (hw43b), index runs (hw43), texture checks by write tracking (hw42); fragment program by tracking: 0 hits, out (hw43e); vertex block: 0 hits, out (hw43b) |
| Walk thread | per-word and per-header work | plain runs (hw32), constant runs (hw30), stores on change (hw40), index words plain (hw43e); the decode loop's 15.8% split for the console (hw43c) |
| Backend worker | moving work off the walk | the queue (hw34), batched wakes (hw39), the present (hw43b); the worker idles ~74% |
| Main thread / jobs | lifted SPU code | approximate floats (hw25), musttail transfers (hw25), preferred-word shadows (hw41), approximate doubles (hw43b); register cache: no gain (hw43b) |
| Sound engine | its code, its DMA | doubles (hw35, hw43b), shadows (hw41), the DMA copy (hw43f) |
| Threads | placement, priorities | measured by runner (hw43c's notes); no hardware thread free |
| Waits | sleeps, locks | the game's 300 us vsync sleeps (~0.35 ms a frame; a spin would starve the workers sharing those threads); lock blocks only at boot; the renderer's idle poll (hw41) |
| GPU | its passes | ~31 ms a batch, not the frame's limit at ~84 ms; only a lower resolution would cut the game's own passes |
| I/O | file reads | at loads only (USB reads, 2 failed opens at 47 s); xsdk's 1 KB stdio requests were fixed earlier (xsdk patch 0006) |
| Logging | log writes | logs at loads and every 10 s only (xsdk logging shares the asset USB) |

Left for the console: the decode loop's split, the DMA timing, every change since hw43 on hardware, and an `-O3`/LTO
A/B against those numbers.

## 2026-11-29: hw43f, the SPU DMA copy (hw43e not run)

Re-reading hw40b's [spuprof] for anything not yet built: the sound engine spent 640 ms of every 10 s issuing DMA, 108,186
commands moving 418 MB (~3.9 KB each, ~5.9 us each: ~0.66 GB/s, a 128-byte line every ~190 ns, the plain cache-miss
rate of hw40b's [bench]). The command's own bookkeeping is a few flag tests; the time is the copy's misses.

**Built:** spu_dma_copy (runtime/spu/spu_dma_copy.h, used by spu_dma.h's GET and PUT; F360_SPU_DMA_PLAIN=1: memcpy):
on the console each 128-byte line copied with the source line 8 ahead asked for (dcbt: ~39 ns a line against ~190 in
the [bench], once the page is in the TLB); a GET's destination lines in local store (the SPU's own) wholly inside the
transfer zeroed first (dcbzl: not fetched to be overwritten); a PUT's destination (guest memory, read by other threads)
asked for as stores (dcbtst), never zeroed. The PC copies as before. work/vmx/dma_copy_test.c on the big-endian test
host, built as the console builds it: 60,000 transfers of every size and alignment pairing (59,135 by lines), the copy
equal to memcpy's and no byte outside the destination changed. Its effect shows on the console in [spuprof]'s "ms
issuing them" (hw40b: 640 ms of 10 s) and the jobs' times in [jobprof].

**Checked:** PC build (unchanged there: the copy is memcpy off the console). Not checked: the console.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 ed5ab9946cd3dfcf87abf39bec7efcd76bcb89fb (8,359,936 bytes), replacing the
unrun hw43e (copy in work/hw43f). Patch 0006 regenerated with the new header (the old one in
work/*-before-hw43f.patch); all ten reverse-apply, 85 of 85 files.

## 2026-11-29: hw43e, the table's last two rows measured (hw43d not run)

hw43d's table dismissed "program inputs" and "word by word" on reasoning. Both are measured here; one change kept.
hw43e replaces hw43d (everything since hw43 and this).

**Built:**
- **Index array address and format as plain state** (rsx_dispatch.c's effect table; F360_HW35_OFF 16777216: marked
  again): a new per-method count of the 3D words taken one at a time (a run the plain and constant paths refuse) found,
  in the PC tutorial's level a 600 flips: DRAW_INDEX_ARRAY (0x1824) 534,098, BEGIN_END (0x1808) 491,986, INDEX_ARRAY
  address and format (0x181C, 0x1820) ~237,000 each, the vertex program's upload window (0x0B80-0x0BFC) ~22,000 a word.
  0x181C and 0x1820 are only stored (no case in rsx_dispatch_method, not in gcm_legacy_method_has_effect, the engine
  reads them at the draw); they were marked as effects with the whole 0x1800-0x1824 block. Now plain: words one at a
  time 2,101,294 -> 1,614,064 a 600 flips (-23%). A refused run's plain prefix is also stored at once
  (rsx_dispatch_plain_prefix): none in this level (the game sends those two words in a run of their own).
  plain_run_test (x86, big-endian, 400,000 runs, 2,605 split at a prefix): every state equal.

**Measured, taken out:**
- **The fragment program not read again while its pages stand unwritten** ("program inputs", where eng_guest_programs
  runs first each draw): 0 of 238,217 draws a 600 flips found the program's pages unwritten since its last read; the
  game patches the programs' inline constants before every draw. The read each draw is the data. Taken out.

**Measured, not changed:**
- What still goes word by word: the draws themselves (0x1824, 0x1808: ~1.03 million words a 600 flips, ~2 a draw each)
  and the vertex program uploads (~200,000 words, ~330 a frame, each a program word that changes).

**The table's rows now:** "walk: word by word, 2D words": done (-23%, the rest the draw commands and program uploads,
measured); "walk: program inputs": measured (the read is needed: 0 of 238,217 unwritten). Every other row as in
hw43d's notes.

**The table checked against every report line hw40b's console log has** (each distinct `[tag]`, counted): the costs
measured there are the ones above; these line types hold costs the table didn't name, now measured:
- `[RSX vulkan]` (67 lines): the GPU, 31.2 ms a batch at about one batch a frame (flips 4200: 670 batches; the heaviest
  passes 1280x720 MRT with depth, 9.0 and 7.9 ms). Not the frame's limit while the CPU threads take ~84 ms a frame;
  the limit near 30 FPS. Not changed (the passes are the game's own; only a lower resolution would cut them).
- `[time]` / `[beat]`, syscall 141 (sys_timer_usleep): the game's vsync wait (0x36B690) sleeps 300 us at a time; the
  render thread t11 made 8,045 such calls in 10 s at 79% of its time, ~0.98 ms each (xsdk's sleep granularity, as
  hw41 measured for usleep(1000)); the main thread 787 at 7.5%. Only the last sleep of a wait delays it: ~0.5 ms
  past the vblank against ~0.15 with exact 300 us sleeps, ~0.35 ms a frame (0.4%). A spin would cost more: the job
  workers on hardware threads 0 and 1 run while these threads sleep. Not changed.
- `[LWM-BLOCK]` (40), `[WAIT]` (64), `[sem]` (32), `[evt]` (70): lock, join, semaphore and event waits, logged for the
  first ones: the lock blocks at 2-19 s (boot), the rest thread start-up and the decoder's event loop. No frame cost.
- `[fs]` (56): file opens, 2 failing (ITEM_52.MDL/.GTI at 47 s, a load). No frame cost.
- `[fault]` (49): demand commits, the first 48 logged, at loads. No frame cost.
- `[spu_workload]` (257), `[cellSpurs]` (380), `[spurs-job]` (12): the SPU task and job runtime's waits and starts;
  their time is [spuprof]'s waiting 7% and [jobprof]'s. Covered above.
- `[rehost]`, `[cellSail]`, `[cellSaveData]`, `[cellSysmodule]`, `[cellAudio]`, `[cellAtrac]`, `[cellPad]`,
  `[sceNpTrophy]`, `[cellVideoOut]`, `[cellPamf]`, `[shader pack]`, `[hle]`, `[hle-trace]`, `[SYS]`, `[sys_memory]`,
  `[rwh]`, `[GCM2D]`, `[RSX]`, `[rsx]`, `[spu]`, `[cellGcmSys]`: set-up, movies and diagnostics; no per-frame time
  reported.

**Checked:** PC tutorial runs (hidden): pc43w/x (program tracking on/off: 0 hits), pc43y/z (index words plain or not).
pc43y pixel-identical to pc43x (the same scene variant) at all three captures. Not checked: the console.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 6f6546d7a4f96a7792cf95f08e37b74fb7d3fec8 (8,359,936 bytes), replacing the
unrun hw43d (copy in work/hw43e). Patches 0006 and 0007 regenerated (the old ones in work/*-before-hw43e.patch); all
ten reverse-apply, 84 of 84 files.

## 2026-11-29: hw43d, vertex data read in place, 16-bit indices; every profiled cost accounted for (hw43c not run)

hw43c had two candidates rejected on estimates (16-bit indices, vertex data by address); both are built and measured
here. hw43d replaces hw43c (hw43's, hw43b's, hw43c's changes and these).

**Built:**
- **Vertex streams read in place** (rsx_draw_engine.c rsx_wt_inplace_begin/end, wt_wait_ref; rsx_be_thread.c
  px_draw_native; F360_HW35_OFF 2097152: copied): a native draw's guest-memory stream used to be copied into the queue
  ("draw call: vertices", 1.9% of hw40b's walk) because the game may rewrite it once the walk has passed the draw. Now
  its pages are write-tracked and each remembers the queue position past the last draw reading it in place; anything
  that would make such a page writable (a write fault, the kernel's write or a commit, a decommit) first waits until
  the worker has passed that position, so the worker reads the bytes the draw saw. Streams on pages written often
  (dynamic data: "pages written often, left writable"), constant and detiled streams (host memory) are copied as
  before. While a stream is queued its pages hold a far position, so no write slips between the protection and the
  record. PC tutorial, flips 4200-4800: 460,556 streams (1,886 MB) a 600 flips in place; the walk's copy 1,946 MB ->
  80 MB, 0.10 s -> 0.01 s; writes that had to wait: 6 in the whole run (at the level's start); captures pixel-identical
  to pc43q's at all three. be_thread35_test (x86, big-endian) with every second stream by address: state equal at
  every call.
- **16-bit indices** (rsx_be_thread.c idx16_ok/idx_put, RSX_BE_INDEX16, rsx_draw_backend.index16, the Vulkan backend's
  UINT16 binding; vulkan4xenon takes either; F360_HW35_OFF 4194304: 32-bit): a draw whose vertex count fits (every
  index is below it) gets its indices packed into the queue at 2 bytes each; the backend's ring and the GPU's index
  fetch take half. PC tutorial, flips 4200-4800: 244,229 draws with
  16-bit indices; indices queued 285.8 MB -> 142.9 MB a 600 flips; captures pixel-identical with and without (pc43u
  against pc43v). The walk's index step took 0.03 s against 0.02 on the PC (packing costs a little more than x86's
  memcpy); on the Xenon every store goes through the write-through L1 to the shared L2, so half the bytes written may
  well win there: the console's "the indices" time says which, and the switch turns it back. be_thread35_test: 130,181 draws made with 16-bit indices, the
  backend's state and every index equal to the 32-bit producer's.

**Every cost the console's profile names, and where it stands** (hw40b level 1; the walk's [where] shares, the main
thread's [time] parts, the jobs' [jobprof], the sound engine's [spuprof]):

| Cost (hw40b) | Share | Done | Left, and why |
|---|---|---|---|
| walk: the loop (decoding) | 15.8% | hw36-41 per-header costs; hw43c split | compiled per-header path: loop top 11, the FIFO word's read 105, the header's bookkeeping 133 instructions (cold paths included), the decode region 1,740; ~2,000 cycles a header measured means stalls in the decode: the console's split says where |
| walk: asleep | 11.7% | - | the walk waiting for the game's FIFO (the main thread's work) |
| walk: plain runs | 8.9% | hw40 stores on change, hw41 in place | each changed register now also mixes a value hash (hw43c, 8 multiplies) |
| walk: texture binds | 7.3% | hw42 tracking, hw43b 4-way memo | whole-path binds halved (PC) |
| walk: pipeline + built anew | 6.4% + 3.1% | hw41, hw42, hw43c by value | full lookups -70% (PC) |
| walk: binds queued | 5.8% | hw35 dedupe | vertex block once (hw43b): 0 hits, taken out |
| walk: references | 5.3% | hw43 kept index runs | 98.7% reused (PC) |
| walk: fetch plan | 4.7% | hw43b plan memo | 68% kept (PC) |
| walk: presents | 4.3% | hw43b queued | - |
| walk: constant runs, constants | 3.2%, 2.0% | hw26 dirty ranges | the game writes each object's matrices: the copy is the data |
| walk: texture hashes | 3.1% | hw42 | ~98% skipped (PC) |
| walk: word by word, 2D words | 2.4%, 1.4% | - | methods with effects (immediates, BEGIN/END, transfers): low |
| walk: vertex block | 2.0% | - | constants change every draw (hw43b) |
| walk: state | 1.9% | hw32 memo | kept 223k of 246k draws |
| walk: vertices | 1.9% | hw43d in place | -96% bytes (PC) |
| walk: indices | 1.8% | hw43c strips, hw43d 16-bit | -66% then half again |
| walk: program inputs | 1.6% | hw27 analysis kept | eng_guest_programs each draw: its answer rests on program bytes the game may rewrite (hw41's fragment fast path checks them in place) |
| walk: publish | 0.8% | hw39 batched wakes | - |
| backend worker | idle ~74% | - | not on the frame's path |
| main thread: the job chain | 65.5% | hw25 approx floats, hw41 shadows, hw43b approx doubles | register cache in the lifter: no gain (spills, hw43b) |
| main thread: game code / usleep | 25.4% / 7.5% | - | the game's own code and its own sleeps |
| jobs by runner | - | - | placement: measured in hw43c's notes (no free hardware thread) |
| sound engine | ~93% busy | hw35, hw41, hw43b | DMA issue 6.4% of it; the rest its own code |

**Checked:** PC tutorial runs (hidden): pc43s/t (in place on/off), pc43u/v (16-bit on/off). pc43s matches pc43q at all three captures (0 pixels);
pc43u matches pc43v (0 pixels) and pc43t's paused scene (15 pixels at flip 4602, the animation's usual spread).
be_thread35_test on x86 and big-endian with both paths. Not checked: the console.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 4ad65e5aa20ded4968019af5a80e258689af4563 (8,355,840 bytes), replacing the
unrun hw43c (copy in work/hw43d). Patch 0007 regenerated (the old one in work/*-before-hw43d.patch); all ten
reverse-apply, 84 of 84 files.

## 2026-11-29: hw43c, the remaining candidates measured and built (hw43b not run)

hw43b listed four candidates as ruled out on reasoning alone. Each is now built or backed by a measurement; hw43c
replaces hw43b (hw43's and hw43b's changes and these).

**Built:**
- **Kept pipeline keys by value** (rsx_dispatch.h nors_vhash, rect_vhash, vp_hash; rsx_draw_engine.c eng_pk;
  F360_HW35_OFF 524288: by the epochs, eight): hw43b's counts showed the last kept key failing at a full lookup for
  the vertex program (~7,900 a 600 flips), the fragment program (~4,700) and the sizes (~2,900), never for another
  register: the game's programs take turns in the same slots, and a kept key's epochs move with each turn though the
  values come back. The dispatcher now keeps 64-bit hashes of the values behind nors_epoch, rect_epoch and vp[] (an
  XOR of each register's or word's mix, two 32-bit fmix lanes, updated as a value changes in both the method and the
  plain-run paths, made whole at init and seed); a kept key also holds when the hashes are back to its own, and its
  sizes are compared for the units it read them for (enabled cube, volume and unnormalised units) instead of all of
  rect_epoch's registers. Sixteen kept keys. PC tutorial, flips 4200-4800: keys taken again 1,427 -> 15,884 a 600
  flips, full lookups 20,639 -> 6,182 (-70%). plain_run_test (x86 and big-endian, 400,000 runs): the two paths' hashes
  equal at every run, and equal to hashes made whole from the values every 997th.
- **Strips drawn as strips** (rsx_draw_engine.c, the index step; F360_HW35_OFF 1048576: lists): 98% of the level's
  draws are triangle strips (242,487 of 246,863 a 600 flips), each turned into a list by write_topology_indices, three
  indices a triangle ("draw: indices", 1.8% of hw40b's walk), and those copied again into the queue and the backend's
  ring. A strip without restart cuts now goes to the backend as a strip with its remap table as the index list (the
  pipelines have a variant a topology; vulkan4xenon takes 16- and 32-bit indices and strips). The odd triangles'
  vertices come in another rotation of the same winding; only the first vertex differs, which flat shading would show,
  and the engine draws everything smooth. A triangle list with a remap table also goes as it stands.
  PC tutorial, flips 4200-4800: 235,094 strips a 600 flips drawn as strips; indices queued 841 MB -> 286 MB (-66%);
  the walk's draws 0.6 -> 0.5 s; captures pixel-identical to strips drawn as lists (pc43q against pc43r: 0 pixels at all
  three). The game's triangle lists come unindexed, so that case drew none here.
- **The decode loop's 15.8% in parts** ([where] "the loop: the FIFO word's read / the header's bookkeeping / the
  header's decode"): the loop's per-header bookkeeping is a table lookup, two trace stores and a few compares, and the
  FIFO's 4 KB-page crossings cost ~26 us a frame (~350 KB of FIFO, ~300 ns a TLB and cache miss): neither explains
  ~0.66 us a header (15.8% of ~84 ms over ~20,000 headers a frame). The console's next [where] says which part holds it.
- New lines: draws by RSX primitive; the pipeline line's reasons now counted by value.

**Measured, not changed:**
- **Thread placement**: hw40b's [jobprof] by runner: the main thread (runner 0) and the worker on hardware thread 1
  (runner 3) run a job in about the same time (image 1 0.17 / 0.18 ms, image 4 0.77 / 0.67, image 8 0.49 / 0.58); the
  worker on 4 (runner 2), beside the sound engine on 5, 20-40% slower (1: 0.21, 4: 1.07, 5: 2.83 against 2.29, 8: 0.73);
  the worker on 0 (runner 1), the main thread's, 2-3 times slower a job (1: 0.51, 8: 1.60) but only ~9% of the jobs
  (it runs while the main thread waits). No hardware thread is free: 2 the walk (~88% busy), 3 the backend's worker
  (on the walk's core; hw35 moved a worker off it for the walk), 5 the sound engine (~96%). hw43b's approximate doubles
  take load off 5 and so off the worker on 4.
- **16-bit indices**: "draw call: indices" (the queue's copy) is under 0.8% of hw40b's walk (below the [where] line's
  last entry); strips drawn as strips cut those bytes to about a third. Halving what is left would change the engine's,
  the queue's and both backends' index interface for under 0.3% of the walk.
- **Vertex data passed by address** ("draw call: vertices", 1.9% of hw40b's walk): the guest may rewrite a draw's
  arrays once the walk has passed the draw and before the worker reads them; write tracking sees the write but can't
  give back the bytes the draw saw (that would need copy-on-write at the fault).

**Checked:** PC tutorial runs (hidden): pc43l/m (keys by value on/off), pc43n/o (with the sizes by unit;
off: F360_HW35_OFF 1572864), pc43p (the primitive counts), pc43q/r (strips as strips or as lists). pc43q's tutorial
screens match pc43j's (6 pixels at flip 5102). plain_run_test on x86 and big-endian (the dispatcher's hashes); the
test host (qemu) has no draw engine, so it wasn't run. Not checked: the console.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 93dd6e95978d2bb379fc0b2c066f34337e29f46d (8,351,744 bytes), replacing the
unrun hw43b (copy in work/hw43c). Patches 0006 and 0007 regenerated (the old ones in work/*-before-hw43c.patch); all
ten reverse-apply, 84 of 84 files.

## 2026-11-29: hw43b, the round's list worked through (hw43 not run)

hw43 was staged before every candidate on the round's list had been built or ruled out. hw43b replaces it: hw43's
changes and these. Each candidate below comes from hw40b's console profile ([where], [time], [jobprof], [spuprof]) and
the earlier rounds' notes; each was built and measured, or ruled out for a stated reason.

**Built:**
- **The sound engine's doubles as the host's** (spu_helpers_vmx.h SPU_VMX_APPROX_DOUBLE; console/CMakeLists.txt
  F360_SPU_EXACT_DOUBLE=ON: the exact forms): the exact forms tested every operand and result for a NaN and every
  operand for a denormal, five FPU compares a lane, each a branch waiting on the FPU's condition register. Now the op,
  then a result below the smallest normal flushed to a zero of its sign without a branch (fsel), so no op reads a
  denormal. 0xBA90 (the sound engine's hot routine, ~100 double ops): 14,142 -> 11,562 instructions, FPU compares 556
  -> 112, branches 1,099 -> 446; the XEX 60 KB smaller. work/vmx/spu_dpa_test.c on the big-endian test host: 2,506,450
  lanes of normal operands and results bit for bit; the rest differ only where an operand is denormal or the result
  is a NaN (its payload). The sound engine shares core 2 with a job worker (hardware thread 4), so its time is the
  worker's too.
- **The vertex fetch plan kept from the draw before** (rsx_draw_engine.c dc_plan_kept; F360_HW35_OFF 32768: set up every
  draw): rsx_vertex_fetch_plan_init_layout cleared the ~1.2 KB plan and decoded every attribute's format, offset and
  defaults at each draw ("draw: fetch plan", 4-5% of hw40b's walk). Kept when the layout and every register the set-up
  reads are as at the last set-up and neither draw had inline vertices. PC tutorial: 68% of draws (166,763 of 246,120
  a 600 flips).
- **Four memo entries a texture unit** (sink_bind_textures s_um[u][4]; F360_HW35_OFF 131072: one): a unit taking turns
  between textures found its one entry holding the other and took the whole path (decode, surface and depth scans,
  cache lookup; ~2.4 us a bind on hw31's console). PC tutorial: binds kept 422,676 -> 450,870 of ~481,000; whole-path
  binds 58,191 -> 30,079.
- **The present queued** (rsx_be_thread.c px_present, OP_PRESENT; F360_HW35_OFF 262144: drain and present): the walk
  waited at each flip for the backend's worker to empty the queue, then presented itself ("presents", 4-5% of hw40b's
  walk) while the worker sat idle. Now the worker presents in order behind the frame's draws and the walk goes on
  (the queue's room bounds how far ahead it runs). be_thread35_test (x86 and big-endian): 279,044 calls made in order,
  the backend's state equal at every call.
- New report lines: "fetch plans kept from the draw before ... binds kept in a unit's other memo entries"; the pipeline
  line's "the last kept key not taken, by why".

**Built, measured, taken out:**
- **SPU registers in C locals (the lifter's register cache)**: whole functions (each exit and call writing back every
  register) grew the sound engine's code 45% (328,855 -> 477,673 instructions; 0x93C8 14,166 -> 50,102); per loop, the
  FFT loop (281 instructions a pass) went to 353: it uses more SPU registers than the 32 vector registers GCC
  allocates, and they spilled to the stack, no cheaper than ctx->gpr. Capped at the 24 or 12 most used: 283, 279. GCC already keeps a
  register's value between its store and the next load where no local-store write intervenes. Reverted.
- **The vertex block sent once while the constants stand**: 0 of 246,120 draws had the same block (the game writes
  vertex constants, each object's matrices, before every draw). Taken out.

**Looked into, not changed:**
- **The kept pipeline keys across a program change**: of ~15,500 full lookups a 600 flips (PC tutorial), the last kept
  key failed for the vertex program (~7,900), the fragment program (~4,700) or the sizes (~2,900); never for texture
  words or another register. The programs take turns in the same slots, and the epochs a kept key holds move with the
  registers written alongside (0x1FF4 among them) even when every value returns to the kept key's. Catching that needs
  a cache keyed by the values of every register the key reads (any one missed: a wrong pipeline drawn). Next round,
  with the console's "by why" counts.
- **Vertex and index data passed by address instead of copied into the queue** ("vertices" + "indices" ~3.7% of the
  walk): the guest may overwrite a draw's arrays as soon as the walk has passed it, before the worker reads them;
  write tracking can't close that window.
- **16-bit indices** (half the index bytes copied): about half of "indices" (~0.9% of the walk), a change across the
  engine, the queue and the backend.
- **Thread placement** (job workers on 0, 4, 1; the sound engine 5; the walk 2; its worker 3): each placement was
  set by a console measurement (hw22-hw39); no new data says another is better.
- **The decode loop and plain runs** (~25% of the walk): hw36-hw41 took its costs one by one; no single cost stands out
  in hw40b's samples without a finer console profile.

**Checked:** PC tutorial runs (hidden): pc43g/h (plan memo and unit entries on/off), pc43i/j (present queued or not),
pc43k (all, with the pipeline counters). pc43i (all on) reached the paused scene and matches pc43a at all six
captures to 15 pixels (max 1); pc43k matches pc43j's tutorial screens (6 pixels at flip 5102). The scenes differ
between runs as before: the wall-clock pad script ends in START presses around flip 4600.
Not checked: the console. The XEX holds every report line above, and 0xBA90 at 11,562 instructions.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 4aa2aea8475066c9834f9a516e62559944b16095 (8,343,552 bytes), replacing the
unrun hw43 (copy in work/hw43b). Patches 0006 and 0007 regenerated (the old ones in work/*-before-hw43b.patch); all
ten reverse-apply, 84 of 84 files.

## 2026-11-29: hw43, the heap in 64 KB pages, kept index runs, write tracking checked at boot (hw42 not run)

The round's goal stands (every speed improvement built before the test build). hw42 was staged with the heap in
64 KB pages deferred and the console's write-tracking path never run; hw43 replaces it (hw41's, hw42's and these).

- **newlib's heap in 64 KB pages** (xsdk patch 0009-heap-large-pages, src/sbrk.c; the title sets
  `xsdk_heap_large_pages = 1` in console/platform/rehost_xsdk.c): sbrk reserves with MEM_LARGE_PAGES and commits in
  64 KB pages; the big blocks newlib maps apart (__xsdk_heap_map, 256 KB and up) come in 64 KB pages when there are
  any, else in 4 KB ones as before. hw40b's bench: a random load 304 ns in 4 KB pages, 187 in 64 KB ones; with a dcbt
  ahead 247 / 39; a store 133 / 29. Everything the re-host mallocs lives there (the draw engine's caches among it).
  A 64 KB-page commit can fail later where 4 KB pages wouldn't, and newlib takes new sbrk memory only above what it
  has: from then on the heap goes on in physical memory in 4 KB pages (0xE0000000 up), 1 MB regions, each above the
  last (fallback_sbrk). The log says "sbrk: the heap may grow to N MB from 0x4..... in 64 KB pages", and "sbrk:
  the heap goes on at ..." if it ever falls back. Host test (work/vmx/sbrk_test, the patched
  sbrk.c against kernel stubs): 424 growths, 40 fallback regions, every address rule newlib relies on held.
- **Kept index runs** (rsx_draw_engine.c dc_fused_index_cached; F360_HW35_OFF 16384: off): dc_fused_index_run read
  each draw's whole index run from guest memory twice (its bounds, then each index rebased): "references" was 4-7%
  of hw40b's walk. A run kept (its rebased indices and bounds, 1,024 slots, 1 MB at most) is taken again while the
  write tracking says none of its pages was written since (eng_wt_track before the run is read; eng_wt_clean at each
  use). PC tutorial: 231,900 of 234,900 runs taken again a 600 flips, 65 KB kept; the walk's references 0.13 s ->
  0.03 s a 600 flips (pc43b, the cache off, against pc43a).
- **The console's write tracking checked at boot** (rehost_xsdk.c f360_wt_init): a page of its own made read-only,
  written by title code, the fault taken by rh_fault_handler, the value read back; one protect call and one fault's
  round trip timed. "[wt] self-test passed: a protect call N ticks (x us), a write's fault and resume N ticks (x us)
  -> write tracking on"; any step failing leaves it off (each texture checked as before hw42). And: protect calls
  failing 16 times stop new tracking ("[rsx engine] write tracking stopped"), faults still taken.
- **File reads into tracked pages** (rehost_xsdk.c xsdk_file_buffer_hook): the kernel's write into a read-only page
  can fail the read rather than fault (as into a reserved page; the PC's ReadFile does), so every NtReadFile's
  buffer is made writable first. sys_fs and cellFs already
  did it (vm_commit); the movie headers, save data, fonts and image decoders read through newlib straight into guest
  memory and didn't.

**Checked:** PC tutorial runs, hidden. pc43a (the cache on) against pc43b (off), the level's paused scene at flips
4600-5100: 15 pixels apart (max 1), as two runs of one build. pc43c and pc43d (the final build) draw the level right,
but reach flip 4600 at an earlier moment of it (132,182 draws by flip 3600 against pc43a's 130,064): the pad script
runs on the wall clock and ends in START presses around flip 4600, so a few frames' shift in loading decides whether
the game is paused there. Against pc42c, pc43a's corner figure and katamari are at another moment of their animation,
as runs have been before (pc35c is pixel-identical to pc42c; pc38b and pc41b differ from it in the same corner).
work/pc43flips.ps1 replays the pad schedule on the flip clock (PAD_CLOCK=flips) for the same input in both runs:
pc43e (hw43 on) against pc43f (F360_HW35_OFF=16384, F360_WT=0), 9 of 18 captures pixel-identical; the other 9 are
clock-driven animation (the loading swirl, the movie's frame, the Now Loading King). On that clock flips 4600-5100
fall on loading screens, not the level (the pad's 62.5 a second there is the wrong rate for flip requests).
The test host (qemu) runs none of this (no draw engine, glibc's heap), so it wasn't run.
Not checked: the console. The self-test says at boot whether write tracking works there; "sbrk:" lines say where
the heap went.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 b513eb3db3fd9cfa56f5964e60af404bf2d1c105 (8,404,992 bytes), replacing the
unrun hw42 (copy in work/hw43). Patch 0007 regenerated (the old one in work/*-before-hw43.patch); all ten reverse-apply,
84 of 84 files. xsdk patch 0009 added.

## 2026-11-29: hw42, hw41 and the rest of the round's list (hw41 not run on the console)

The user set the round's goal: every speed improvement found, built before the next test build. hw41 was staged with
some left open; hw42 replaces it (hw41's changes and these).

- **Guest write tracking** (rsx_draw_engine.c "guest write tracking"; F360_WT=0: off): a cached texture's guest pages
  are made read-only before its bytes are read (the platform's f360_wt_protect: NtProtectVirtualMemory on the console,
  VirtualProtect on the PC); a write faults, the platform's handler calls rsx_wt_fault (page writable again, marked
  written, the instruction run again), and a texture whose pages all stayed protected and unwritten since its last
  check skips the check (the sparse hash, or the full one). A page written 8 times stays writable (dynamic data). No
  lock: each page's state is one word changed by compare-and-swap (a fault comes on any thread, a low-priority job
  worker's too, and a lock held by a preempted thread would stall the others). Before anything commits guest memory
  (vm_commit: the kernel may write the range next, a file read; the console's demand commits and the PC's
  vm_commit_veh, which would make protected pages writable behind its back) the pages there are made writable through
  the tracker; a decommitted range is forgotten. PC tutorial: ~98% of texture checks skipped (e.g. 15,065 of 15,364 in
  600 flips); writes faulted mostly while loading (10,210 in one 600-flip window), 20 pages left writable; the
  opening movie's pictures still change (its buffers fault, then stay writable).
- **SPU contexts in 64 KB pages** (spu_context.h spu_context_alloc/spu_context_free, console/platform/rehost_xsdk.c
  f360_spu_ctx_alloc; F360_SPU_CTX_HEAP=1: the heap): each SPU thread's and policy slot's context (its 256 KB local
  store) from cached physical memory in 64 KB pages, kept for reuse: the sound engine's store was 64 4 KB pages, the
  whole of the Xenon's D-ERAT. Every free of a context goes through spu_context_free.
- **The pipeline key kept across texture changes** (rsx_draw_engine.c s_pkx; F360_HW35_OFF 8192: by nors_epoch only):
  eight kept keys, each also matched across a change to the texture units' registers while every other key register
  stands (rsx_dispatch nors_ntx_epoch) and the units' key words match (format less location and, but for depth
  formats, mip count; address, control 0, remap, filter). The PC tutorial didn't need it (its misses change programs
  too); the report line counts its hits ("across a texture unit's registers") for level 1.
- **Disabled texture units not decoded** (eng_unit_on): the full pipeline lookup, the cube, volume and unnormalised
  scans decoded all sixteen units; a disabled one now gives what its decode would to every one of them.
- **[mem] heap** every 10 s (console): newlib's heap in use, held and the most held. A heap in 64 KB pages has to be
  committed ahead (a large-page commit that fails later can't be undone with newlib's sbrk), so its size comes from
  this line; with hw41's [bench] line (large-page virtual memory and stacks) it decides the next step.
- spu_workload: the ppc64 test host links again (hw41).

**Checked:** PC tutorial runs pc42a/b/c: captures as pc41b's (the prompt and icon animate); the movie captured at
flips 1750/1775 with different pictures. plain_run_test with the new epoch (400,000 runs), const_run_test. The test
host (qemu, SPU_PREF_CHECK on) 180 s: 3,133 flips, no shadow mismatch, clean exit.
Not checked: the console's protection calls and fault path (the PC's VirtualProtect/VEH stand in; the console's
handler already resumes kernel-mode faults on guest buffers for its demand commits).
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 42a2ba63108d6d9bf8f6030fe2cdf86d60295988 (8,400,896 bytes), replacing the
unrun hw41. Patches 0006, 0007 and 0009 regenerated (the old ones in work/*-before-hw42.patch); all ten reverse-apply.

## 2026-11-28: hw40b's profile and bench; hw41, the lifted SPU code's preferred words

hw40b (81b58f2e). work/hw40b (hashes checked).

**[bench]** (the console's own costs, at boot): random lines in 8 MB, 4 KB pages / 64 KB pages: a load used at once
304 / 187 ns, with a dcbt 16 ahead 247 / 39, eight loads before their use 306 / 190 (no overlap: the in-order core
stalls on the first), a store 133 / 29; stores within 16 KB 9.2 ns, 512 KB 15.3. 4 MB by memset 1,438 MB/s, by
dcbzl then stores 1,972. A word handed to another hardware thread and back: 68 ns on one core (2-3), 111 (2-4),
160 (2-0). So: prefetch works only in 64 KB pages (in 4 KB ones the TLB miss drops it); everything the game's guest
memory holds is in 4 KB pages (0x00000000-0x3FFFFFFF is the kernel's 4 KB-page range, and the re-host maps guest
addresses one to one); passing work between threads is cheap.

**[where]** (the renderer's threads, sampled each ~2 ms), the first level: the walk's thread the loop's own decoding
15-18%, plain runs 8-11%, the draw's pipeline 6-8% (+3-4% built anew), texture binds 6-15%, binds queued 5-7%,
references (the index scan) 4-7%, fetch plan 4-6%, constant runs 2-4%, texture hashes 2-3%, program inputs 2-3%,
asleep 2-12%: no single step dominates. The backend's worker idle ~70-77%: recording 10-13%, descriptors and uniforms
6-9%, copies into the rings 3-4%. The pipeline lookup's parts (600 flips): the programs 2.5 s (~4 ms a flip: each
fragment program read twice a draw), the texture units' state 1.0-1.2 s, the key 0.3, the table 0.08.

**The main thread** ([time] t1): imports 61-66%, nearly all cellSpursRunJobChain (SPURS_JC_SYNC walks the chain there);
it ran ~13% of the jobs itself (runner 0), so ~50% is waiting for the workers at lists and SYNCs; game code ~25%.
Jobs: ~11.8 s of work every 10 s (image 5 6.0 s, 4 2.2, 1 2.0, 8 0.7, 2 0.5); the sound engine 9.6 s.
Both the walk and the main thread are near full at ~12 flips a second: speeding one alone moves the rate little.

**Lifted SPU code on the Xenon:** the sound engine's hot routine (0xBA90's FFT loop, ~36% of its time) is 281 PowerPC
instructions a pass for 59 SPU ones, with ~6 load-hit-stores a pass: every `ctx->gpr[N]._u32[0]` (an LS address, a
branch condition) was the vector stored to the stack and a word loaded back, ~50 cycles each.

**Changed for hw41:**
- **Preferred-word shadows** (tools/spu_lifter.py; SPU_LIFT_SHADOW=0 lifts as before): each SPU register's preferred
  word kept in a C scalar beside the vector where the instruction is simple to follow (immediates, add/subtract,
  logic, compares, shifts, moves, selb, 16-bit multiplies, carry/borrow, clz, xshw, local-store loads (the first word
  read again from the same bytes), rdch/rchcnt). LS addresses, branch conditions, indirect targets, returns and channel
  writes use it; a register without one is read from its slot in the context (spu_helpers.h spu_pref_ld: a plain
  load on the console, not the stack round trip). Labels, calls and stops forget them. Image 5 compiled: stack round
  trips 486/380 -> 306/213 (stores/loads), instructions -2%; the sound engine's FFT loop 6 -> 0 a pass (same 281
  instructions). The console's sound engine lift is work/spu_elf, a copy of the PC build's pc/build/generated_spu
  (re-copied; the old one in work/spu_elf_before_hw41); the jobs' lift is re-run each time now (--relift).
- **Channel ops without the register by value** (spu_wrch_u32, spu_rdch_u32): the DMA parameter channels (LSA, EAH,
  EAL, size, tag, tag mask), which spu_wrch only latched in the context, are plain stores in the lifted code; reads
  return a scalar, the vector built from it.
- spu_drain.c: the drain's second thread-local looked up at its first hop (each an emutls call on xsdk, after every
  lifted call).
- **The fragment program found at its last address first** (rsx_draw_engine.c eng_fp_fast; F360_HW35_OFF 4096: off):
  when the bytes there still match the kept copy, that is the program and its size; no size scan, no search. Words
  read whole on big-endian hosts (rsx_fp_decompiler.c fp_rd) and compared four at a time.
- rsx_be_thread.c native_ok: the last layout's answer kept, the memo exact (whole layouts), a 32-bit hash: hw40 hashed
  the 74-byte layout a byte at a time with 64-bit FNV every native draw.
- cellGcmSys.c: on big-endian hosts plain and constant runs read the FIFO's words in place (they were copied to a stack
  array and read straight back, a load-hit-store a word).
- rehost_main.c: the renderer's idle wait polls put every ~10 us with the PPE's delay hint (db16cyc, or 31,31,31: the
  core's other thread takes the slots), up to 1 ms, instead of usleep(1000) (~2 ms on xsdk) (F360_IDLE_SLEEP=1: the
  sleep).
- New lines: "[jobprof] the chain's walker waited" (at SYNCs and lists, and how soon after the last job it woke);
  [bench] a thread's stack and NtAllocateVirtualMemory with MEM_LARGE_PAGES (8 MB each, random loads and stores):
  whether job contexts (on the workers' stacks) and the heap could have 64 KB pages.
- The ppc64 test host builds again (the [spuprof] sampler's placement is console-only).

**Checked:** SPU_PREF_CHECK (each shadow compared with its register at every use; tools\build_pc.cmd prefcheck,
F360_SPU_PREF_CHECK=ON for the test host): the PC tutorial to flip 9000 twice and the ppc64 test host under qemu 240 s
four times (up to 4,088 flips; the last with the re-lifted sound engine, 52,227 checks compiled in): no mismatch. be_thread35_test on x86 and big-endian with line zeroing
(81,137 native draws). bench_test under qemu. PC run pc41b: the tutorial's captures as pc40a's but for the animated prompts (the pause menu's prompt cycles
between "Select / Back" and "Retry"; this run caught it at another phase) and the spinning icon.
The test host's new line: the chain's walker waited at SYNCs ~2.8 s of every 10 s (~1,950 waits), woken ~40 us after
the last job finished: the waits are the jobs' own time, not the hand-off.
Not changed, and why: guest memory in 64 KB pages (impossible: the identity mapping sits in the 4 KB range); the
heap's pages (this round's [bench] line decides); textures' and index buffers' per-frame checks (need write tracking);
a pipeline key memo across texture format changes (~3% of the walk, needs per-unit derived state).
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 682c2d037f341f759c3485ce7e80298fa252498e (8,392,704 bytes); hw40b's log and
watch file deleted from the USB (copied to work/hw40b first, hashes checked).

## 2026-11-28: hw40 back to the dashboard at once; hw40b

hw40 (790b7ded). work/hw40 (hashes checked, the log and watch file deleted from the USB). The first [bench] line, then
a fault on hardware thread 0: a write to 0x0000000C in newlib's _free_r, from f360_microbench's free(heap)
(rehost_xsdk.c). hw40's dcbzl fill started at malloc's pointer: dcbzl zeroes the whole 128-byte line an address falls
in, and the line holding the block's first bytes also holds its header, so free() read a zeroed size. The PC build
has no f360_microbench, so only the console ran it.

**Fixed for hw40b:** the fill starts at the block's first whole 128-byte line (and stops a line short of 4 MB).
Everything else as hw40.
**Checked:** work/vmx/bench_test.sh: the bench's code cut from rehost_xsdk.c, its xsdk calls stubbed, run under
qemu-ppc64 (big-endian, dcbzl): hw40's code aborts in glibc's free ("free(): invalid pointer"), hw40b's runs to the end
with the heap sound afterwards, the ping-pong threads started and joined. Any dcbzl on memory not from f360_big_alloc
or an aligned allocation needs the same rounding.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 81b58f2e49fd2f2411c53802a3f50c69941d1766 (8,417,280 bytes).

## 2026-11-28: hw40, the all-in profiling build (hw39 not run on the console)

The user: stuck around 10 FPS for several builds; rather one build that gives every number needed than another round
that stops for more. hw39 was staged but not run, so hw40 replaces it with hw39's changes plus everything below, in one
run. What it is meant to answer: where the walk's ~1 us a command header outside draws goes (hw38: handling 20.4 ms a
flip, decoding 6.3), where inside a draw the time goes by step, what the backend's worker does with its time, and what
stores, prefetches and handing work to another hardware thread cost on the Xenon (the renderer split's price).

**Added for hw40:**
- **Where each renderer thread is, sampled** (rsx_draw_engine.h g_rsx_where): the walk's thread and the backend's worker
  write a tag for the region they are in (one store each; the FIFO loop, NOP runs, jumps, flip words, semaphores,
  constant and plain runs, word by word, 2D, each step of a draw (entry, program inputs, references, fetch plan, state,
  pipeline, pipeline built anew, texture binds, hashes, uploads, indices, constants, binds queued, the call's vertex
  block, vertices, indices, publish, after), waits for the worker, clears; the worker's binds and state, draw entry,
  descriptors and uniforms, copies into the rings, recording, submits, fence waits, idle). The [spuprof] sampler
  (hardware thread 0, each ms) counts them: "[where] the walk's thread" and "[where] the backend's worker" lines every
  10 s, each region's share of the samples.
- **[bench] lines** (f360_microbench, at the start): random lines in 8 MB (4 KB and 64 KB pages) loaded and used at
  once, the same with a dcbt 16 ahead, eight loads issued before their use, a store each; random stores within 16 and
  512 KB; 4 MB written by memset and by dcbzl then stores; a word handed back and forth between hardware threads 2-3
  (one core), 2-4 and 2-0 (other cores).
- **A register stored only when its value changes** (rsx_dispatch.c rsx_dispatch_method and the plain runs), the plain
  runs' counters (state, pipeline, render-state, image-size epochs, the last pipeline register) in locals stored once:
  hw37-39 read and wrote two of them for every word. On the Xenon each store goes through to L2.
- **No 1 ms sleep after a drain that stopped at a flip with the next frame's commands already queued**
  (cellGcm_fifo_more_after_flip): the present and the next drain follow at once.
- **The rehost profile's slots** (rehost.h rh_slot): thread ids 0-11 one each, later ones 12-15. Mod 16 had the main
  thread (id 1) share with the sound streams' short-lived threads (17, 33, ...), and its [time] line was gone in levels.

**Checked:** plain_run_test (400,000 runs: registers, seen bits, constants and the four epochs as the per-word path)
and const_run_test (200,000); be_thread35_test twice on x86 and big-endian under qemu with the line zeroing. PC run pc40a
(F360_MOVIE_DIR): the tutorial's captures as pc39b's but for the animated prompts (0.17% of pixels); the walk outside
draws, sampled: decoding 196 ms, handling 376 ms (pc39b 221 and 439). The PC has no [where] or [bench] lines (console
only). Patches 0006 and 0007 regenerated (the old ones in work/*-before-hw40.patch); all ten reverse-apply.
**Staged:** E:\Apps\forever360\f360.xex, SHA-1 790b7ded5154012109cd70305e90b1665283da44 (8,417,280 bytes), replacing the unrun hw39.

## 2026-11-28: thirty-eighth hardware run (hw38): the opening at ~13 pictures a second; hw39

hw38 (ECBB75ED). work/hw38 (hashes checked, the log and watch file deleted from the USB).

**The opening movie** (watched 24 s): "684 calls in 24.2 s, 720 decoded, 346 converted, 317 shown; decode 26.8 ms a
frame, convert 13.4 ms, copy 2.3 ms": ~13 pictures a second (hw36 ~5). Meanwhile the renderer's walk was busy ~34% of
the time on the movie's texture, ~24 ms a new picture: its 960x544 A8R8G8B8 frame decoded for the host texel by texel
(rsx_texture_layout.c had its word-at-a-time path for little-endian hosts only), then uploaded. The walk is hardware
thread 2, beside hw38's decoder on 3: one core carried ~65 ms of work for each picture.

**The first level (flips 2400-3000):** 600 flips in 50.6 s (~11.9 a second; hw36 9.8, though 634 draws a flip against
863: another part of the level). The walk busy 83.9%: draws 26.7 s, outside them 15.7 s (decoding 3.8, handling 12.2).
The pipeline looked up again 155,825 times, 20,212 of them from the kept key with the render state hashed again (hw37);
the register written last now mostly 0x1A04 (a texture's format, 79,321). A draw's call: the indices' step 1.89 s for
469 MB, ~5 us a draw, against the vertices' 0.83 s for 1,089 MB. Queue lines zeroed in place: yes.
- **The sound engine's DMA** ([spuprof]): ~130,000 commands and ~460 MB every 10 s, 0.7 s issuing them and 0.15-0.2 s
  in tag waits: ~9% of its time. The rest is its own code: routine 0xBA90 ~33%, the code around 0x9F00-0xA200 that
  drives it ~25%, 0xD1C0, 0x12540, 0x5860 a few per cent each.

**Changed for hw39:**
- **The movie decoder on hardware thread 0** (F360_HW_MOVIE), the main thread's, which mostly waits while a movie plays.
- **Linear A8R8G8B8 and D8R8G8B8 textures decoded a word at a time on big-endian hosts** (rsx_texture_layout.c, patch
  0009): guest A,R,G,B read as one word is (v << 8) | (v >> 24) as R,G,B,A (D8R8G8B8's alpha 255), the bytes
  decode_texel gives. Every such upload in the game, the movie's pictures among them.
- **The backend's worker woken in batches** (rsx_be_thread.c publish_ex; F360_HW35_OFF 1024: every publish): a sleeping
  worker is signalled once 16 draws or 64 KB have gathered since the last wake, or whenever the engine is about to wait
  on it (a drain, a full ring); its timed wait (2 ms) collects the rest. hw38's ~5 us a draw in that step was the lock
  and signal at nearly every draw. The report line counts the wakes.

- **A texture over 64 KB checked every other frame** (rsx_draw_engine.c eng_texture_slot; F360_HW35_OFF 2048: every
  frame) unless the engine saw it written (render targets and transfers mark it): the level's checks were ~5 ms a frame,
  each sparse sample of a large texture a miss to memory. A large texture the CPU rewrites shows at most a frame late.
- **The pipeline lookup's parts timed** (sampled with the draws): the programs, the kept lookups' checks, the texture
  units' state, the constants and the key, the table, pipelines built ("the pipeline lookup's parts" line).

The user, during this round: did this round work on level 1 too, and go the extra mile for the 360. What hw38 showed
about level 1: nearly all that is left is the cost of memory on the Xenon (a miss ~200-300 ns) spread over many small
steps; the larger ideas not taken yet are guest RSX memory in 64 KB pages (the TLB; but its first-touch commits would
grow in 64 KB steps with ~30 MB free in the level), GPU-resident copies of static vertex and index data (no per-draw
copies), and the pipeline lookup's full path (~26 us, ~260 a frame) once its parts are measured.

**Checked:** work/vmx/be_thread35_test.c on x86 twice and big-endian under qemu with the line zeroing: every draw's
bound state and bytes as issued, every direct call after its queue. PC runs pc39a and pc39b (with
F360_MOVIE_DIR): the tutorial's captures as pc38a's but for the animated prompts; the worker woken ~7,200 times in
600 flips (~244,000 draws).
Patches 0007, 0008 and 0009 regenerated (the old ones in work/*-before-hw39.patch); all ten reverse-apply.
Not checked: the console; the big-endian texture path runs only there (its bytes follow decode_texel's case for
0x85/0x9E, worked through above).
**Staged:** hw39, E:\Apps\forever360\f360.xex, SHA-1 4820A836 (work/hw39_f360.xex); hw38's log in work/hw38.

## 2026-11-28: hw38 (replaces hw37, not run): the movies on a free hardware thread, a faster picture conversion

The user, before running hw37: can the slow movies play at their speed even with the game slow, the files being
converted already? hw37's changes are all in hw38.

**From hw36's log (the opening movie, skipped after 3.2 s):** "97 calls in 3.2 s, 63 decoded, 16 converted, 15
shown; decode 42.8 ms a frame, convert 31.9 ms, copy 2.3 ms": ~5 pictures a second for a 29.97 fps movie. The
renderer presented ~32 times a second meanwhile, so it wasn't the limit. hw13 (before hw22 moved every SPU thread to
hardware thread 5) decoded in 16.6 ms and converted in 13.2: cellSail's decoder thread sits on 5 as well
(F360_HW_SERVICE), beside the sound engine that works ~95% of the time, and the two took turns.

**Changed for hw38:**
- **The decoder on hardware thread 3** (F360_HW_MOVIE, rehost_xsdk.c): the renderer backend's, which a movie leaves
  nearly idle.
- **The picture's conversion** (libs/codec/sail_convert.h sail_frame_convert, patch 0008; F360_SAIL_PLM_CONVERT=1:
  pl_mpeg's own): the chroma terms per 2x2 block as pl_mpeg has them, each luma and clamp from a table, a pixel one
  word store instead of three byte stores, and on the console each destination line zeroed in place (dcbz128) before
  it is written. The stage pictures are 128-byte aligned and start zeroed; the alpha byte (pl_mpeg leaves it as it
  was) is written 0, as it was in them. The synchronous fallback (F360_SAIL_SYNC=1) keeps pl_mpeg's.

**Checked:** work/vmx/sail_convert_test.c against plm_frame_to_argb and plm_frame_to_rgba on the converted
OPENING.mpg: all 1,841 frames in both orders byte for byte on x86 (0.71 ms a frame against 1.11), 120 frames
big-endian under qemu-ppc64 (2.95 against 7.90 ms), and again with the line zeroing (F360_CONSOLE, dcbzl). PC runs: pc38a (the
tutorial, captures as pc37a's but for the animated prompts and the spinning object) and pc38b with F360_MOVIE_DIR at
work/movies (the opening and MAIN_01 through the decoder thread: 54 decoded, 54 converted, 50 shown in 1.8 s, the
conversion 0.9 ms a frame).
Patch 0008 regenerated with sail_convert.h (the old one in work/0008-cellsail-movie-player-before-hw38.patch); all
ten reverse-apply.
Not checked: the console (whether the decode alone, ~17 ms by hw13, now keeps up).
**Staged:** hw38, E:\Apps\forever360\f360.xex, SHA-1 ECBB75ED (work/hw38_f360.xex); hw37 (72E44FCC) was never run.

## 2026-11-28: thirty-sixth hardware run (hw36): where the sound engine's time goes; hw37

hw36 (551F72FD). work/hw36 (hashes checked, the log and watch file deleted from the USB). shader_misses.txt grows by
the same three programs each run (9EBBEF1F, F6CD63F5, 326B85E9: 19 distinct since hw34, none new; xost refuses them,
see hw32). [Wrong for two of the three, hw71: xost compiles F6CD63F5 and 326B85E9 as they are; they had only never been
put in the pack.]

**The first level (flips 3000-3600):** 600 flips in 61.0 s (~9.8 a second; hw35 9.4). The walk busy 89.5%: 863 draws a
flip at ~65 us, 20.9 s outside the draws.
- **The walk outside the draws, sampled:** method headers' reading and decoding 5.8 s, their handling 15.4 s; jumps,
  NOP runs and flips 0.8 s. A two-word plain run (0x1740, vertex formats) ~1 us: the register file's cache lines.
- **A draw's call on the walk's thread:** the vertex block 0.89 s, the vertices 1.50 s (1.69 GB), the indices 2.70 s
  (0.71 GB, the topology's rebuilt u32 lists). "Queue lines zeroed in place: no": hw36's test for dcbz128 asked for
  `__powerpc__`, which the xSDK GCC doesn't define (`__PPC__`); the line zeroing never ran.
- **The pipeline looked up again** 205,292 times in 600 flips, each after a state register; the register written last:
  0x1840 (texture CONTROL3: pitch, depth) 60,569; 0x0310 (blend enable) 53,095; 0x0318 (blend factor) 36,617; 0x1A04
  (texture format) 34,393; 0x0A70 (depth write) 7,496.
- Textures: 46,596 full hashes (hw35 85,159), 0.95 GB hashed (1.19), the checks 3.35 s (3.79).
- **The sound engine** ([spuprof], ~5,000 samples each 10 s): waiting 6-16% of them; by the last call's return
  address: 0xC110 29-40% (routine 0xBA90's own loop, after its call to 0xB448), 0x9FC0 13-22% (the DMA helpers:
  0x12F40 issues, 0x12F98 waits on the tag), 0xA1F0 ~10% (0x12F98), 0xD1C0 6-10% (0x15990), 0x12540 4-8%, 0x5860 2-6%
  (0x12FC0, DMA), 0x7770 2-6% (0x6C30). So about a third of its time is around its DMA, a third its DSP routine.

**Changed for hw37** (F360_HW35_OFF bit 512 new):
- **The queue's line zeroing on** (rsx_be_thread.c: `__PPC__`); dcbzl now in the binary.
- **seen[] written once a register** (rsx_dispatch.c DSP_SEEN, seen_bits): its readers only ask whether a register was
  ever written; every write had touched a second cache line to count it.
- **CONTROL3 with the image sizes** (rect_epoch): out of pipe_epoch; and the kept pipeline holds across them only when
  no enabled unit is unnormalised, a cube map (its mask asks width == height) or a volume (depth > 1) -- hw36's guard
  looked at unnormalised units alone.
- **The render state alone re-hashed** (nors_epoch, s_pk; 512): the key's other parts (programs, textures, masks,
  inputs, targets) kept while only render-state registers moved (blend, depth, stencil, alpha test, cull, colour masks,
  depth bounds, z control); then the key is the kept part with the render state hashed in, and the table looked up.
  0x0208 (the surface format) stays out of that set: the key's sRGB test reads it too.
- **The sound engine's DMA timed** ([spuprof] DMA line: commands, MB, ms issuing; tag waits, ms in them).

**Checked:** work/vmx/plain_run_test.c (now also comparing pipe_epoch, rect_epoch, nors_epoch and seen_bits) 400,000
runs and const_run_test.c 200,000, both without a failure; the PC tutorial (pc37a): every capture
  as pc36b's but for the pause screen's animated prompts and the spinning object; 2,100 of its 23,700 lookups took the
  kept key.
Patches 0005, 0006 and 0007 regenerated (the old ones in work/*-before-hw37.patch); all ten reverse-apply.
**Staged:** hw37, E:\Apps\forever360\f360.xex, SHA-1 72E44FCC (work/hw37_f360.xex); hw36's log in work/hw36.

## 2026-11-27: thirty-fifth hardware run (hw35): the costs of memory on the Xenon; hw36

hw35 (29618B42). work/hw35 (hashes checked, then the log and watch file deleted from the USB; shader_misses.txt kept,
now 170,667 bytes). The user: the menus' audio is distorted and keeps playing, stretched, into the next menus and the
loading screen; "we need to enhance performance more".

**[bench]** (rehost_xsdk.c f360_microbench, ns each): a timebase read 14.5 (the 64-bit pair 28.9), sync 53.0,
lwsync 11.7, a call 5.6, a store then its load 16.1, a dependent multiply-add 4.3; a dependent load within 16 KB 1.6,
within 512 KB 20.1, over 8 MB in the heap's 4 KB pages 315.9, over 8 MB in 64 KB pages 199.8; a 4 MB memcpy 1,058 MB/s
in 4 KB pages, 1,617 in 64 KB pages. So the profile's own reads were never the cost; a miss to memory is ~1,000
cycles, a third of it the TLB in 4 KB pages.

**The first level (flips 2400-3000):** 600 flips in 64.0 s (~9.4 a second, as hw34). The walk busy 85.9%: 893 draws a
flip at ~65 us (hw34 79): vertex fetch 8.1 s of 600 flips (the program's inputs 1.6, references 2.9, remap 0.2, plan
3.5, conversion 0.0), program and pipeline 6.6 (pipeline kept 56% of draws), textures 6.2 (checks 3.8, 1.19 GB
hashed), the backend's call 6.7, the rest 5.5; outside the draws 20.1 s (~87,500 method words a flip, the per-header
costs as in hw34: 0.4-1.4 us). The backend's queue: 1.23 million calls, 4.11 million skipped as repeats; binds before
the draw 2.0 s (hw34 5.9). Every draw went as the guest's arrays (534,008 of 536,027), 307,208 with a constant stream.
GPU ~22 ms a present.
- **The sound engine** (taskset 10071900): 9.1-9.7 s of work in every 10 s, the menus and the level alike, no less than
  hw34: hw35's doubles (spu_vmx_dfa ...) weren't its cost. Its rounds (one per WAIT_SIGNAL) come 450-800 times in 10 s:
  it renders the sound slower than it plays, so the sound runs on, stretched, after the scene that started it. It
  saturates hardware thread 5; the job worker beside it on 4 runs image 1's jobs at 0.49 ms against 0.17-0.21 on the
  other runners.
- **Is the sound the frame's limit?** Not now: the game's render thread still waits on its flip ~88% of its time and
  the walk is busy 86%. It costs a whole hardware thread, though, and slows the worker that shares its core.

**Changed for hw36** (F360_HW35_OFF bits 32-128):
- **The queue's records sized to what they carry** (rsx_be_thread.c gather_vs_tmp): the program's vertex block is
  gathered first and the draw's record reserved at its size; hw35 reserved the whole 7.5 KB block's room every draw, so
  the ring moved ~9 KB a draw through memory that was never in the cache.
- **The queue in 64 KB pages** (g_rsx_be_alloc, console: rehost_xsdk.c f360_big_alloc, cached physical memory) and its
  lines zeroed in place before a record is written (dcbz128, `dcbzl`; 32): a line written without being read from
  memory first. Only lines wholly inside the free part of the ring.
- **The guest's vertex lines asked for** (a prefetch of each, up to 64) before the draw's record is reserved, so their
  misses overlap.
- **Small textures (16 KB or less) hashed in full every other frame** (64), their sparse check in between.
- **The FIFO prefetched** 512 bytes ahead at each header (128).
- **The pipeline kept across texture size writes** (rsx_dispatch.c rect_epoch; 256: a size write ends the kept pipeline, as before):
  the image-size registers (0x1A18 + 0x20 n, the vertex units' 0x0918 + 0x20 n) no longer move pipe_epoch; a kept
  pipeline with an unnormalised unit (which bakes the sizes in) is kept only while rect_epoch stands. The PC tutorial's
  new reasons line named 0x1A18 the register written last before 13,500 of its 24,000 lookups; with the change, 23,400
  remain, the last register now 0x1A04 (the format, written with the size, which the pipeline does read). The level's
  own reasons come with hw36's log.
- **New report lines:** a draw's call on the walk's thread (the vertex block, the vertices, the indices, with bytes),
  the walk's sampled headers split into reading and decoding against their handling, the pipeline looked up again by
  why (and the register written last when it was a state register), and **[spuprof]**: a thread on hardware thread 0
  reads each SPU task's link register every ~1 ms (its task in WAIT_SIGNAL counted as waiting) and prints its busiest
  call sites every 10 s (spu_workload.c, console only).

**Checked:** PC tutorial runs pc36a (all but the size change) and pc36b (all): every capture as pc35c's but for the
pause screen's animated prompts and the spinning object; the walk's split on the PC: headers' reading 208 ms, handling
383 ms in 600 flips. work/vmx/be_thread35_test.c again (the vertex block gathered first): hashes equal on x86, and
big-endian under qemu-ppc64 with the queue 64 KB-aligned so its lines are zeroed in place (F360_CONSOLE,
BE_TEST_ALLOC): every draw's state and bytes as issued, no record zeroed before the worker read it. Patches 0005, 0006
and 0007 regenerated (the old ones in work/*-before-hw36.patch); all ten reverse-apply.
Not checked: the console (the gains; [spuprof]'s first look at the sound engine).
**Staged:** hw36, E:\Apps\forever360\f360.xex, SHA-1 551F72FD (work/hw36_f360.xex); hw35's log in work/hw35.

## 2026-11-26: thirty-fourth hardware run (hw34): fast boot, menus at full speed, the first level ~9 fps; hw35

hw34 (F6ABC58B). work/hw34 (hashes checked, then the log and watch file deleted from the USB; shader_misses.txt kept).
The user: the game boots much faster (no long black screen before it runs), the menus feel full speed, no hitches at
all; the menus' audio still sounds distorted; level 1 gets "pretty slow". "Overall by far the best build"; keep going
on performance, any kind of change that gets to 30 fps.

**The first level (flips 2400-3600):**
- 600 flips in 63-67 s, ~9 a second (play flips once a game frame). The walk busy 85-94% of the time, ~99 ms a flip:
  831 draws a flip at ~79 us (vertex fetch 11.4 s of 600 flips: references 4.5, plan 2.2, conversion 4.5; program and
  pipeline 5.7; textures 6.7, of it change checks 3.7 with 1.16 GB hashed; the backend's call 4.5; binds before the
  draw 5.9), and 19.8 s outside the draws (~80,000 method words a flip; ~0.4-1.4 us a header in the table).
- The GPU: 27.6 ms a batch, ~21.6 ms a present: not the limit. The game's render thread (t11) waits on its flip ~92%.
- The backend's thread: ~10 calls queued a draw, each published with a full fence (~1.2 us a call on the walk's
  thread), the worker ~16% busy. Draws as the guest's arrays: 45% in the level (the tutorial 100%).
- The sound engine's task (taskset 10071900) works 8.8-9.5 s of every 10 s in the menus as in play: saturated, which
  is the distorted sound. (The console's local-store accessors are already VMX, spu_helpers_vmx.h: not that.)

**Changed for hw35** (F360_HW35_OFF bits; rsx_draw_engine.c rsx_hw35_off):
- **The backend's queue** (rsx_be_thread.c): records published once a draw (one fence) instead of at each call (2);
  a bind or dynamic state equal to the last of its kind queued is not queued (1); what was queued is forgotten at
  every call made directly (the queue emptied) and at every clear. The worker reads the engine's flag every 16 records
  and at the end of a batch, and times batches, not records.
- **Profiling sampled:** the walk's per-command table times one header in 8 (F360_WALK_SAMPLE), a draw's parts one
  draw in 4 (F360_DRAW_SAMPLE), both scaled up in the report; every draw's whole time is still read. A 64-bit tick is
  two timebase reads, not three. hw34 read the timebase ~75 times a draw and once a header.
- **The walk's words** straight from guest memory (cellGcmSys.c gcm_rd), not through the console's out-of-line
  vm_read32: the run copies, the 3D words, the NOP scan, the header.
- **Index scans by words** (4): the fused run's lowest and highest index and its occurrence table two 16-bit indices
  a load, the minimum and maximum without branches.
- **pipe_epoch** (8; rsx_dispatch.c): the pipeline lookup is kept from the last draw across writes to the vertex
  arrays' formats (0x1740-0x177C, about one a draw in the level), the viewport and the scissor, none of which the
  pipeline is built from (the engine's input layout comes from the program's inputs alone).
- **An attribute with no array** (16): the program reads it, its type or size is 0, so every vertex takes its
  constant (the plan's default_value). It goes as one more native stream, float4s in the guest's byte order repeated
  for each vertex, instead of converting the whole draw. PC tutorial: the only reason draws were converted (~10%).
- **Why draws were converted**, counted ("draws converted, by why"), and the program inputs' time split from the
  references in "vertex fetch parts".
- **Job workers on hardware threads 0, 4, 1** (were 3, 4, 1): the walk's core keeps only the backend's thread besides.
- **The sound engine's doubles** (runtime/spu/spu_helpers_vmx.h, patch 0006; SPU_SCALAR_DOUBLE: as before): its
  routine at LS 0xBA90 (~70% of the engine) holds ~100 double-precision operations (dfm 41, frds 28, dfs 24, dfa 9).
  spu_helpers.h rebuilt each doubleword from two words for a little-endian host: on the Xenon a load-hit-store at
  every move between the vector, integer and float registers, several a lane. On the console the register's bytes are
  the two doubles as they stand: dfa, dfs, dfm, the four multiply-adds and frds now load and store them directly,
  with the same NaN, denormal-operand and sign rules. work/vmx/spu_dp_test.c (qemu, big-endian): 3,000,000 random and
  special operands each (zeros, denormals, Inf, quiet and signalling NaNs, the single and double limits), every result
  bit for bit the scalar form's.
- **[bench] lines at the start** (rehost_xsdk.c f360_microbench, ~0.1 s): a timebase read, sync, lwsync, a call, a
  store then its load, dependent loads in 16 KB, 512 KB, 8 MB of 4 KB pages and 8 MB of 64 KB pages, memcpy MB/s.

**Checked:** PC tutorial runs pc35a (the queue and walk changes), pc35b (with pipe_epoch), pc35c (with the constant
streams): every capture matches pc34f's but for the pause screen's animated prompts (0.4-0.7% of pixels, in that box
only). Skipped calls 2.1 million of 2.46 million in 600 flips. work/vmx/be_thread35_test.c (600,000 random steps
through the queue against a mock that keeps what it was bound): every draw, clear and direct call saw exactly the
binds the engine had made before it, with and without the skipping; every direct call after its queue was made.
pc35c: every draw of the scene as the guest's arrays (26,100 of them with a constant stream), the captures as pc35b's
but for a spinning object on the shelf caught at another angle. Patches 0006 and 0007 regenerated (the old ones in
work/*-before-hw35.patch); all ten reverse-apply.
Not checked: the console (whether the sound engine now keeps up, the level's own reasons for converting, the costs the
[bench] lines will give).
**Staged:** hw35, E:\Apps\forever360\f360.xex, SHA-1 29618B42 (work/hw35_f360.xex); hw34's log in work/hw34.

## 2026-11-26: hw34 (replaces hw33, not run): the backend on its own thread, vertices as the guest's arrays, three slots

The user, after hw33 was staged: do all three big renderer jobs before the next console run. hw33's log ring and
diagnostics-off defaults are in hw34. Every change below has an F360_HW34_OFF bit (rsx_draw_engine.c rsx_hw34_off).

**From hw31's level log (flips 2400-3000):** vulkan4xenon's own replay was cheap (3.7 us a draw, ~2 ms a present).
Each game frame flips twice. The second flip, ~22 ms after the first submitted the frame's big batch (27 ms of GPU
work), switched back to that slot and waited for it: "waits for the slot to record into: 768, 3.7 s", 593 at the
present. "Descriptors and uniforms" 3.2 s, the vertices' conversion 5.0 s (~50,000 a frame, VMX-bound by memory).

**Changed for hw34:**
- **Three batch slots** (1; rsx_vulkan_backend.c s_eb.slot[3], vk_eb_switch round the ring, vk_eb_wait_other all
  others). Rings per slot 8+4+1+3 MB (48 MB for the three; two took 44): the PC tutorial's batch peaks were vertices
  6.8 MB (native) or 8.8 (float4), indices 2.9, uniforms 0.3, staging 1.2. The every-600-flips line gives the peaks
  (vk_eb_report); F360_VK_RINGS=<v,i,u,s> MB sets them.
- **Kept descriptor sets and blocks** (2): both constant blocks are UNIFORM_BUFFER_DYNAMIC in Xenos mode (every set of
  the guest and split layouts bound with two offsets, the legacy path's 0). A batched draw whose units, samplers and
  block sizes equal the set it last wrote binds it again at its own offsets (s_setm; s_res_gen moves on every object
  released); a vertex or fragment block equal to the last one put in the ring takes its slice (s_ubm). PC tutorial:
  sets kept 76% of draws, fragment blocks 90%, vertex blocks 10%.
- **Commands not repeated** (4): pipeline, viewport, scissor, stencil reference, depth bounds and the set (with its
  offsets) only when they differ from the last recorded in the pass; every command again at each pass begun and after
  each clear inside one (vulkan4xenon may draw a clear with its own state). PC: ~4.9 a draw not recorded.
- **Vertices as the guest's arrays** (8): a draw whose references are one run of vertices (fused or consecutive) and
  whose attributes are ordinary per-vertex arrays in a native format (float 1-4, half 2/4, ubyte4 norm/scaled,
  short2/4 norm/scaled), 4-byte aligned, mapped for the run, is copied as the guest's records: up to four streams
  (attributes within one stride of each other share one), no float4 conversion (rsx_draw_engine.c dc_native_layout,
  backend draw_native and its per-pipeline native variants, rsx_draw_engine.h rsx_be_vlayout). The console copies; the
  PC swaps each component on the way. A layout the backend refuses (a fifth layout for a pipeline, a format the device
  lacks) is converted after all. PC tutorial: 89% of draws, none refused; frames identical to the converted run's.
- **The backend on its own thread** (16; rsx_be_thread.c): the per-draw calls (binds, dynamic state, draws, clears)
  go into a 6 MB queue with copies of what they point at (the vertex block gathered for the bound pipeline, the
  vertices or the guest's streams, the indices), made in order by a worker; every other call waits for the queue to
  empty and is made directly, as are the console's keep-alive and present-finish. Full fences between each side's
  publish and its read of the other's sleep flag, and 2 ms timed waits as a backstop: the first PC run without them
  hung at 65 s (a lost wake-up, x86's store-load reordering). On the console the worker goes on hardware thread 3
  (F360_BE_HW=<n>), the default priority, above the job worker there.
- xsdk log ring (patch 0008) and screen traces and captures off, from hw33.

**Checked:** PC tutorial runs (work/pc34.ps1; work/run/pc34a all off, b the backend changes, c with native vertices,
e with the thread): every one draws the tutorial and its pause screen right; c against a matches but for an animated
object and the prince's outline (the pause caught a moment apart); e ran the 150 s through flip 9000 with the engine
waiting for the queue ~2.6 times a frame (66 ms in 600 flips). The walk on the PC 1.8-1.9 s per 600 flips all off,
1.4-1.6 with everything. Tests: work/vmx/be_thread_test.c (374,303 random calls through the queue against a mock
backend: every call made, in order, with the same bytes; every direct call after its queue), log_ring_test.c (hw33).
vulkan4xenon reports VERTEX_BUFFER for all twelve native formats and takes stride and offsets in 4s, 16 streams.
Not checked: the console (its BE reads of the 8- and 16-bit formats rest on vulkan4xenon's table), the level.
Patch 0007 regenerated with rsx_be_thread.c (the old one in work/0007-...-before-hw34.patch); all ten reverse-apply.
The final build's PC run (pc34f) went the 150 s too: the worker busy 0.7 s in 600 flips, the engine waiting 28 ms.
**Staged:** hw34, E:\Apps\forever360\f360.xex, SHA-1 F6ABC58B (work/hw34_f360.xex); hw33 (36E09B80) was never run.

## 2026-11-26: thirty-second hardware run (hw32): the Village Square and the Cosmos right; level 1 stopped by the log

hw32 (9638D267). work/hw32. "The Village Square and RoboKing's Cosmos both work now but there were some long loading
hitches this time. And then when reaching the end of the loading screen for level 1 it just froze the console and I
powered off manually." ~317 s, 4,144 flips. The console's clock is unset (every boot starts 2005-11-22 12:00), so the
files' times across runs say nothing.

**The screens:** right, by the user; the 2D split (hw31's finding: inline transfers writing NV4097's alpha-test words)
is the change that touches them. No new shader miss (work/shaders/misses32: hw31's 17).
**The stop:** flip 4144, the level's first frame (~150 passes of 1-12 draws, its textures' first uploads closing
passes), never ended. From <=250 s the beats show flips 4144 and drains 92,700 standing, ~5 draws and 2.5 passes a
second. The watch's last 16 records (313.6-316.7 s): every pulse going, the mixer and audio going, the log 200 writes
a second, and the renderer (role 2) holding the log's lock in all 16; the flusher's 177 flushes standing, its "busy"
rising. The log on the drive ends at 300 s, its size as last flushed. Cause: screen 7 (the loading screen, steady 40
frames at frame 4143) armed the pass lines for flips 4144-4146. A "pass:" line is a fprintf to newlib's unbuffered
stderr, written a piece at a time (~80 pieces), and xsdk wrote each piece to the USB synchronously under the log's
lock (~5 ms each while the level streamed): ~400 ms a pass line. Nothing froze; the renderer crawled.
**The hitches:** ~2 s at flips 800 and 1500 (the periodic captures, written from the renderer's thread), and each
traced screen: its pass lines (~400 ms each), its capture (vulkan4xenon's timeline: submits of 216-219 ms, the
1280x720 read-backs) and its half-size pass images.
**Speed:** no level numbers (the level never passed its first frame); flips 3000-3600 (Village Square, Cosmos) are
mostly the traces. Kept from the draw before there: render state 13,260 of 34,202 draws, texture units 17,050 of
32,785 binds, indices straight to the range 24,790 draws.

**Changed for hw33:**
- **The log through a ring** (xsdk patch 0008, tools/xsdk/patches/0008-log-ring.patch): once the title calls
  xsdk_log_ring_start (f360_watch_start, 2 MB), write_line copies into the ring under the log's lock and
  xsdk_log_pump writes it to the file in pieces of up to 256 KB outside that lock, under its own (taken before the
  log's, never after). The watch's flusher pumps (every 100 ms for 3 minutes, then every second) and flushes;
  xsdk_log_flush, xsdk_log_try_flush and xsdk_log_close pump too, and the fault handler flushes before it ends the
  title. A full ring drops lines and says how many. No thread that logs waits on the drive.
- F360_SCREEN_TRACE and F360_CAPTURE off (both still work when set).
- tools/xsdk/build_console.sh: ninja -j6 (JOBS).

**Checked:** the ring's logic (work/vmx/log_ring_test.c, copied from the patch with the kernel's calls stubbed): four
producers, 800,000 numbered lines of 20-500 bytes through xsdk_log_write and the stderr path, a pump on its own
thread: a 64 KB ring with a slow pump (734,158 dropped, all counted, every line in the file whole and in order), 256 KB
and 2 MB rings (all 800,000, the ring wrapping ~850 and ~110 times). The console build links the ring (f360 after libxsdk.a); the
renderer and its PC frames are unchanged this round, and the test host has no xsdk log, so no PC or test-host run.
**Staged:** hw33, E:\Apps\forever360\f360.xex, SHA-1 36E09B80 (work/hw33_f360.xex).

## 2026-11-26: thirty-first hardware run (hw31): no crash; the Village Square still black, RoboKing's Cosmos streaked

hw31 (59901A2E). work/hw31. "The Village Square scene is still all black, and the RoboKing Cosmos looks like black
with pink patches everywhere." ~270 s, ~3,280 flips; the first RoboKing level played to the end of the run.

**Memory:** free 33-46 MB in the level (hw30 3 MB before its crash); 1,049 low-memory texture releases by flip 3000, no
emergency age-out, no fault.
**The screens:** the capture at flip 800 is black at all three stages; flip 1500 (RoboKing's Cosmos stage select) has
the menu and text right and the purple faceted background only at the left edge and in horizontal streaks over black.
A PC run from the console's save (work/hw31/gamedata; work/run/vs1-vs6) reaches the Village Square and draws it right:
three passes a frame (93 draws into the 1280x720 target at 0x02C70000 and its zeta, mostly DXT5 under one pipeline; a
320x180 copy; a full-screen copy into the display buffer). Its programs are all in the pack but 99164A87, and the pack's
SPIR-V matches the PC's byte for byte but the cache header's build date. With depth lost at every pass start
(F360_SIM_ZLOSS=1, rsx_vulkan_backend.c) the PC still draws it right, so depth across passes isn't it: the cause is in
what vulkan4xenon does with these passes, which hw32 traces.
**Shaders:** four new misses: 99164A87, F9AD090C, 56AB06E6 (in hw32's pack) and 9EBBEF1F, which divides a texture
coordinate by gl_FragCoord.w: xost refuses it (a Xenos pixel shader has no fragment depth), so it stays out
(work/shaders/xenos_refused) until the vertex programs carry w in an interpolant.
**Speed** (the level, flips 2400-3000): 8.3 flips a second, 120 ms a flip. The walk 82.7 ms: 758 draws at 77 us
(vertex fetch 18.8 ms, pipeline 11.2, textures 8.5 -- hashing 5.6, 1.85 MB a frame --, the backend 12.0, the rest 6.5)
and 24.3 ms outside the draws over ~88,000 method words. The game's render thread waits on its flip ~80% of the time;
SPU jobs ~8.6 s of work every 10 s over four runners; the GPU ~30 ms a present.
**Found:** the walker handed the 2D objects' words (subchannels 2-6) to the draw engine's one register file by
method & 0x1FFC: each inline transfer's POINT, SIZE_OUT, SIZE_IN and NV3062 offset (0x0300-0x030C) landed on NV4097's
dither, alpha test enable, function and reference, ~1,450 transfers a frame in the level.

**Changed for hw32:**
- **Screen traces** (F360_SCREEN_TRACE=16 on the console, rsx_draw_engine.c st_present): each new pass layout (pass
  sizes, target counts, zeta or not, draws or none, and the pipelines drawn with) steady for 40 frames, up to 16:
  vulkan4xenon's pass trace re-armed (tools/xsdk/patches-v4x/0001-trace-arm.patch, applied by build_console.sh), the
  pass lines for three flips, a capture, and 12 frames on one frame's passes at half size (f360_passes.txt,
  f360_scrNN_pass*.ppm/.pgm, ~1-4 MB a screen). PC: the Village Square is screen 6 (st2).
- **Shader pack 44**: the 41 and 99164A87, F9AD090C, 56AB06E6 (work/make_pack_hw32.sh; hw31's set in
  work/shaders/console_hw31_staged).
- **Kept from the draw before** (rsx_dispatch.c state_epoch: a write that changes a state register's value, not the
  data methods): the render state and the pipeline lookup while nothing they read changed; each texture unit's bind
  while its nine registers, the frame and the cache's and surfaces' generations are the same. PC tutorial: 90% of draws,
  88% of binds.
- **Indices straight to the whole range** (dc_fused_index_run): an indexed draw whose batches run end to end, one pass
  over the guest indices for the range, then the remap's table from them; no references array, no remap pass, no plan
  scan (rsx_vertex_fetch_plan.refs_consecutive). PC tutorial: 232,200 of 244,200 draws.
- **The walk**: runs of 3D state words with no effect beyond the register file in one call (rsx_dispatch_plain_run);
  2D words to gcm_2d_method only; NV308A colour words copied as a run (gcm_2d_inline_run).
- **The texture hash in four lanes.** A first try seeded the two extra lanes from the running state and lost nearly
  every change (the tutorial's 1024x1024 glyph cache was never uploaded again: text in fragments); they start from
  constants each line (work/vmx/hash4_test.c).
- F360_HW32_OFF=<mask> turns each off for a bisect: 1 the 2D split, 2 kept render state and pipeline, 4 kept texture
  units, 8 the fused indices, 16 the plain runs, 32 the old hash.

**Checked:** PC tutorial frames identical to hw31's at flips 4700 and 5100 with the kept work and the fused indices
(fe32pc2); with the walker's runs the game reaches those flips sooner (the pause screen's toy in another pose), the
help dialog and pause text right after the hash fix (hashC: the glyph cache uploaded 87 times, as before); the Village
Square from the console's save right, traced as screen 6 (vs6). Tests: plain runs against word-by-word dispatch
(work/vmx/plain_run_test.c, 400,000 runs, 0 failures), constant runs (0), fetch and remap on the big-endian test host
with the consecutive hint (62 million checks, 0), the hash (2,000 single-byte changes, all seen). The 240 s test-host
run was stopped: its build has no draw engine (no "[rsx engine]" line in hw31q1), so nothing this round changed runs
there; since hw13 it has come back clean every round. Patches 0006 and 0007 regenerated (old ones in
work/*-before-hw32.patch); all ten reverse-apply, every changed file in one.
**Staged:** hw32, E:\Apps\forever360\f360.xex, SHA-1 9638D267 (work/hw32_f360.xex), profiling vulkan4xenon with the
trace patch.

## 2026-11-26: thirtieth hardware run (hw30): the tutorial finished; the map screen black; out of memory in a level

hw30 (61CB0F46). work/hw30. "I completed the tutorial and loaded into the first RoboKing level. It crashed to
dashboard while playing the level. Also the map screen (the picture book etc) is showing as all black." ~440 s,
~6,100 flips.

**The end:** free memory (the heartbeat's MmQueryStatistics) ~56 MB through the tutorial, then 37 MB at 370 s, 6 MB at
400 s and 3 MB at 430 s, as the level loaded; from line 8601 vulkan4xenon's "GPU memory not allocated"
(MmAllocatePhysicalMemoryEx 64-384 KB failing, 156 lines), then "[fault] code C0000005 at 000AA400 ... write to
18B90000" on hardware thread 0: a guest page the handler could not commit, and the title ended. Demand commits grew
only ~10 MB (2,412 -> 2,567); the rest was the renderer's: the engine's texture cache (1,024 entries) evicts only when
full, so every tutorial texture's image was still held when the level's ~260 new ones came (each texture lives twice:
in guest memory and as a vulkan4xenon image).
**The map screen:** shader_misses.txt (cumulative on the USB) grew from 4 programs to 13: six missed between 340 and
360 s (the map screen: vertex A2BD3D45, C29866B3, 557F5E60; fragment 310BFB9E, 8066A820, 192EDDFC), three at the
level (278EA85B, C1FC8B38, 7C28CF60); a program the pack lacks draws nothing. The four older ones (60A4C1E1,
AC119471, 4F47B7E0, 6CA24995) missed in the tutorial since hw14.
**The walk** (tutorial, flips 2400-3000, 11.1 a second, 542 draws): 68.7 ms a frame, ~100 us a draw (hw29 126); the
remap still ~11 us a draw, ~40 ns a reference.

**Changed for hw31:**
- **The 13 programs in the pack**: tools/misses_split.py cuts shader_misses.txt into one HLSL file a program (each
  checked against its logged hash); tools/hlsl_cache (built by its build.cmd: ps3recomp's rsx_shader_spirv.cpp and the
  PC's glslang) translates them in Xenos mode into a PS3RECOMP_SPIRV_CACHE folder, work/shaders/xspirv7, as a PC run
  over those scenes would; work/make_pack_hw31.sh remakes the pack (41: the 28 old ones byte for byte, + 13) and the
  bundle (--optimize, 41). xost takes all 13. The old set is in work/shaders/console_hw30.
- **Idle textures give their images back** (rsx_draw_engine.c eng_textures_age_out): every 32 frames, those not bound
  for F360_TEX_IDLE_FRAMES (300) frames are released and dropped from the cache; with the console's free memory under
  40 MB (g_rsx_free_mb_fn, rehost_main.c rh_title_free_mb), those idle 30 frames too; under 24 MB before a new image,
  and when an image can't be made (then tried once more), those idle 8 frames are released in place. The entry being
  uploaded is protected. PC (F360_TEX_IDLE_FRAMES=60): 109 released and re-uploaded on use, frames right.
- **The remap's first pass without branches** (flags by OR, bounds by masks), and counters of the path each draw took:
  "[rsx engine] flips N: remap paths (draws/references): consecutive, whole range, direct table, hashed; textures
  cached, idle and low-memory releases, emergency age-outs". On the PC nearly every reference takes the whole range.

**Checked:** PC tutorial frames right (fe31pc, fe31pc3); the test host 240 s clean (hw31q1, 4,095 flips); the fetch and
remap tests (63 million lanes, 3,000 remap cases, 0 failures). Patch 0007 regenerated (old one in
work/0007-*-before-hw31.patch); all ten reverse-apply. **Staged:** hw31, E:\Apps\forever360\f360.xex, SHA-1 59901A2E
(work/hw31_f360.xex).

## 2026-11-26: twenty-ninth hardware run (hw29): 11.3 flips a second, the walk 70 ms; the parts named

hw29 (D466D1F4). work/hw29. "Done, check the USB": ~235 s, ~2,800 flips, no fault loop, no stop.

**The walk** (flips 1800-2400, 53.1 s, 11.3 a second; hw28 8.6): 41.9 s (79%), 70 ms a flip (hw28 87), 515 draws:
vertex fetch 24.5 ms a flip (hw28 34.7: references 2.6, remap 5.9, plan 4.9, vertices 11.1; ~70,000 vertices from
~120,000 references), program and pipeline 7.7 (9.7; every fragment program's constants now from a known structure),
textures 4.8 (12.0: uploads 0.17 s in 600 flips against 4.3), the backend's draw 8.5 (copies into its rings 1.9,
descriptors and uniforms 3.9), the rest 5.2; outside draws 18.2 ms (~59,000 method words, 0.31 us each).
**The walk by command** (F360_WALK_PROF, per 600 flips): 0x1EFC transform constants 1.86 s (1,989 headers and 22,600
words a flip), 0x0400 615 ms, 0x1808 begin/end 472 ms (outside the draws), jumps 449 ms (~1,930 a flip), 0x0304 434,
0x030C 329, 0x0300 325 (0x0300-0x0400 on subchannels 2-5: NV3062 surface set-ups and NV308A inline transfers, ~450 a
flip, through the walker's per-word loop), then 3D state methods at 0.4-1 us a header. The profile's own timebase
reads (three a header) cost ~2-3 ms a flip; outside draws grew from hw28's 14.3 with them.

**Changed for hw30:**
- **The remap's shortcuts** (rsx_vertex_remap_build): consecutive references (draws from arrays) are their own
  vertices; a draw whose range holds fewer vertices than references fetches the whole range in order (index = vertex
  - lo), no table. The table's read-after-write stalls on strips' repeated vertices went with it.
- **The fetch plan for the layout's attributes only** (rsx_vertex_fetch_plan_init_layout; ~9 us a draw for all 16).
- **Transform constants in one call** (rsx_dispatch_const_run through rsx_draw_engine_const_run): an incrementing run
  in 0x1EFC-0x1F7C from the walker's engine-only run path. Checked against the per-word dispatch: 200,000 random runs,
  register file, write counts, constants and dirty range equal (work/vmx/const_run_test.c).
- **Subchannels 2-6 on the engine-only run path** (cellGcmSys.c): each word to the engine and then gcm_2d_method, as
  the per-word loop routes it, without that loop's per-word address translation and diagnostic tests.
- **Xenos-mode descriptors** (rsx_vulkan_backend.c vk_eng_write_descriptors_to): the unused separate image/sampler
  arrays (every unit's view and sampler looked up) no longer built each draw.
- **The walk profile**: one 32-bit timebase read a header (rsx_engine_ticks32). **New timers** in "the rest":
  "the rest: state, indices, constants, after the draw".
- Tests: work/vmx/vfetch_many_test.c now checks the remap by meaning (each occurrence's slot holds its reference, the
  slots distinct, no more than the references) over all four paths: 3,000 cases, 0 failures; the fetch 63 million
  lanes, 0 differences.

**Checked:** the PC build renders the tutorial (work/run/fe30pc; there 0x1EFC 35 -> 16 ms in 600 flips, remap and plan
halved); the test host 240 s clean (hw30q1, 4,152 flips, no fault loop); the tests above; all ten ps3recomp patches
reverse-apply (0006, 0007 regenerated; the old ones in work/*-before-hw30.patch). **Staged:** hw30,
E:\Apps\forever360\f360.xex, SHA-1 61CB0F46 (work/hw30_f360.xex).

## 2026-11-26: twenty-eighth hardware run (hw28): no stop; 8.6 flips a second, the walk 87 ms a frame

hw28 (8C689B6B). work/hw28. "Done, check the USB": ~290 s, 3,428 flips, no fault loop, no stop. The callback stub was
made ("[rehost] the GCM buffer-full callback: a stub at 0x83de8320"); the demand commits stayed at ~2,410 from the
level on. The freeze of hw24-hw27 is gone.

**The walk** (flips 1800-2400, 69.9 s, 8.6 a second): 52.3 s (75%), 579 draws a flip at 126 us: vertex fetch 34.7 ms a
flip (~89,000 vertices from ~152,000 references, 0.39 us a vertex), program and pipeline 9.7, textures 12.0 (uploads
7.2, checks 3.6), the backend's draw 9.5, the rest 6.0; outside draws 14.3 ms (~66,000 method words, 0.22 us each).
The GPU ~25-33 ms a present (vulkan4xenon's 10 s lines). The game's threads wait on the walk: t11 polls labels with
usleep (87% of it), t1 waits on a semaphore 48% (sc 92) beside cellSpursRunJobChain 36%.
- **Texture uploads, ~120-170 ms each** (35 in 600 flips, 129 in the 600 before; the backend's own part 0.1 s in all):
  F360_TEX_LOG=2 (on in f360_defaults.h since hw12's DXT noise) hashed every changed texture byte by byte with a
  64-bit FNV (a dozen instructions a byte on the 32-bit ABI), decoded it a second time into a malloc'd copy, hashed that
  and wrote a log line. 79 of the 252 [texhash] lines are one texture: 0x00B40400, B8 1024x1024, new contents every
  ~17 flips (the PC re-uploads it as often, <1 ms each).
- **The vertex remap** (rsx_vertex_compact.c rsx_vertex_remap_build) probed every draw's references over the largest
  table any draw had needed (mask = the table's capacity): a 260-reference draw spread over megabytes, a cache miss
  to memory a reference on the console (~0.2 us at Xenon's latency; ~150,000 a frame).
- **NOP words**: the walker skips a run of NOPs in one step only with no word diagnostic on, and the draw engine turns
  gcm_word_diag on: every NOP word went through the whole decode on the console.
- **The pipeline key**: ~200 bytes a draw through a byte-serial 64-bit FNV; a fragment program whose inline constants
  changed between draws missed hw26's byte-exact memo and was structurally hashed again.

**Changed for hw29:**
- F360_TEX_LOG off on the console; F360_CAPTURE down to four points (1, 800, 1500, 2600; ~0.5 s of USB writes each).
- **The remap** probes a power of two sized to the draw; a draw whose references share one base and span at most four
  times their count (+64) takes a direct table indexed by place in that range (no hash).
- **The vertex fetch, vertex-major** (rsx_vertex_fetch_many, VMX): every attribute plain and in a vector type, one pass
  a vertex writing its slots in order, the source of the vertex 8 on prefetched (dcbt), one prefetch an array.
  Checked on the test host against rsx_vertex_fetch_one: 63 million lanes, 3,000 random layouts, 0 differences
  (work/vmx/vfetch_many_test.c); the remap's two tables against a naive one, 3,000 cases.
- **NOP runs skipped** with only the draw engine word-wise (cellGcmSys.c gcm_word_diag_engine_only).
- **eng_fnv1a** two 32-bit lanes a word (the pipeline key and the vertex program's hash).
- **The fragment program memo** matches on the instructions alone (32 kept) and collects the constants in the same pass
  (rsx_fp_same_structure_collect); the full hash only for a structure not seen.
- **Timers for the parts still unexplained:** "[rsx engine] flips N: vertex fetch parts: references, remap, plan,
  vertices; fragment constants from a known structure / hashed; the backend's draw: copies into its rings,
  descriptors and uniforms"; and F360_WALK_PROF=1 (on in the console defaults): "[rsx engine] the walk outside the
  draws by command: <method> ms (headers, words, us each); ..." -- the 14 costliest, NOP runs, jumps, lv1 flips.

**Checked:** the PC build renders the tutorial (work/run/fe29pc; the new lines print); the test host 240 s clean
(hw29q1, 4,115 flips, no fault loop); the vertex fetch and remap tests above; all ten ps3recomp patches reverse-apply
(0006 and 0007 regenerated; 0007 now also carries rsx_draw_engine.h, rsx_fp_decompiler.h, rsx_vertex_compact.h;
the old ones in work/*-before-hw29.patch). **Staged:** hw29, E:\Apps\forever360\f360.xex, SHA-1 D466D1F4 (work/hw29_f360.xex).

## 2026-11-26: twenty-seventh hardware run (hw27): the loop report names the stop -- the GCM buffer-full callback

hw27 (63F95B1C). work/hw27. "Crashed to dashboard at end of loading screen for tutorial" (~95 s, flip ~1,076).

**The stop, named:** hw27's new loop report fired: "a read of 1F802F00 at 1F802F00 ... instruction 00000000 ...
faulted 4096 times running", r3 = 0x0F800000 (the GCM context), r4 = 14 (the words wanted), lr guest 0x3FD1EC. An
instruction fetch at ps3recomp's GCM command-buffer-full callback sentinel (VM_HLE_INJECT_BASE + 0x2F00): the page is
committed read/write and not executable, so the fetch faulted, the handler's commit "succeeded", and the fetch
faulted again -- hw24-hw26's endless demand commits. The title then ended as the report path does (the dashboard).
The PC's lifted dispatcher routes that address to hle_gcm_callback (ppu_register_function); the re-host runs the
game's code natively, and its ppu_register_function is a no-op. The game calls the callback only when its ring reaches
its end before the runtime wraps it at a flip, i.e. when the walker is behind (the flip-time wrap needs the walker
128 KB past the ring's start): the console's slow walk got there at random times in play, hw27 during the load.
The flips stopped ~2 s before the report (flip 1,075 at 91-94 s): no 600-flip walk report this run.

**Changed for hw28:**
- **The callback gets native code** (console/rehost/rehost.c): an 8-word stub after the platform rewrites, as an import
  stub but without the TOC store (the game's indirect call saved its own and loaded the descriptor's): r0 = 0xF360CB01,
  a NID ppu_sysprx.cpp registers for hle_gcm_callback, then rh_hle_thunk. cellGcmSys.c puts the stub's address in the
  context's callback descriptor (g_gcm_fifo_callback_entry) and still counts the ring as the runtime's for the
  flip-time wrap. The PC keeps the sentinel.
- **F360_NO_FLIP_WRAP=1** (cellGcmSys.c): no flip-time wrap, every wrap through the game's callback -- the path
  qemu and the PC otherwise almost never take.

**Checked:** the test host with F360_NO_FLIP_WRAP=1 (hw28w): 149 wraps through the stub in 150 s, 2,636 flips (hw27q1
2,637); 240 s clean as usual (hw28q1, 4,153 flips, no watch lines); the PC builds. **Staged:** XEX (SHA-1
8C689B6B...; work/hw28_f360.xex); patch 0006 regenerated (all ten reverse-apply).

## 2026-11-26: twenty-sixth hardware run (hw26): the stops are one access faulting forever; the walk 139 us a draw

hw26 (267C73EC). work/hw26. Two runs: the first stopped at the tutorial's first screen (f360.prev.log, ~110 s, flip
1118) and was left through the guide; the second played on (f360.log, ~220 s).

**The stops (hw24, hw25, hw26):** each began with the heartbeat's demand commits climbing ~80,000 a second while free
memory stayed flat (hw26: 2,406 at 109 s, 52,343 at 110 s, 2.4 million by 152 s; hw24 from ~205 s, hw25 from ~305 s):
one access faulting over and over, the handler's commit "succeeding" each time on a page that was already there, and
the instruction running again into the same fault. Hardware thread 1's default-priority pulse ran at half rate from
then on (a default-priority thread spinning there; the job worker on 1 is at -2). The job watchdog: the main thread's
walk on a SYNC for 3.8 s and on, one async job queued and none running (head 235, tail 236): the one worker woken for
it is the one on hardware thread 1. Not found yet which access faults: the handler logged only the first 48 commits.
The likeliest kind is an unaligned access across a page's end into an uncommitted page, which reports its first
byte, on the committed page.

**The walk timed on the console** (the second run, flips 1200-1800, ~8 a second): 54.5 s of 72.9 s (75%); 534 draws a
flip at 139 us each: vertex fetch 55 us, textures 35, program and pipeline 21, the backend's draw 16, the rest 12;
outside draws 16.5 ms a flip. Against the PC (work/run/fe27pc, the counts below): ~98,600 vertices fetched a frame
(~0.3 us each on the console), ~1,100 texture binds but only ~36 textures checked a frame (the binds' own work, not
hashing, was the texture time), ~66,000 method words a frame.

**Changed for hw27:**
- **A fault on a committed page** (rehost_xsdk.c demand_commit): the page's state asked first (NtQueryVirtualMemory);
  committed, and within 128 bytes of its end, the next page's 64 KB is committed too ("[fault] an access across a
  page's end", the first 16 logged). The same instruction faulting on the same address 4,096 times running is
  reported in full (registers, the instruction word, both pages' state and protection: "[fault] a loop") and the
  title ends instead of spinning.
- **Async jobs wake every idle worker** (cellSpurs.c jc_async_submit), not the one that may sit under the game's
  threads on hardware thread 1.
- **Per-draw work done once** (rsx_draw_engine.c): each texture unit decoded once a draw (five times before); the
  programs found once a draw (twice); what the vertex program says (its size, inputs, branch bits, hash) kept until
  vp[] changes (rsx_dispatch.vp_serial, new on any changed upload word); what the fragment program says (units sampled,
  gamma and expand units) kept with its structural hash; a texture's span (a mip-chain walk) only for its once-a-frame
  check or a new entry. Texture hashes prefetch ahead (1 KB on in the full hash, four samples on in the sparse).
- **Vertex staging 16-byte aligned:** the console's newlib malloc gives 8, and hw26's VMX vertex fetch needs 16 of its
  output, so it likely never ran on the console.
- **The FIFO walker's run path with the draw engine on** (cellGcmSys.c): a run of 3D methods in one IO page goes word
  by word to the engine and then gcm_3d_method, in order, without the per-word loop's address translation and switch
  tests (the engine had turned that loop on for every word). PC: outside draws 0.03 -> 0.02 us a method.
- **The report says more:** "[rsx engine] flips N: textures B binds, C checks (F full, M MB hashed) s, U uploads s;
  binds before the draw s; R vertex references, V fetched (us a fetched vertex); pipeline misses; methods (us each
  outside draws)".

**Checked:** PC tutorial frames right (work/run/fe27pc, fe27pc2); the test host 240 s clean (hw27q1, 4,077 flips,
no watch or fault lines). **Staged:** XEX (SHA-1 63F95B1C...; work/hw27_f360.xex); patches 0003, 0006, 0007
regenerated (all ten reverse-apply).

## 2026-11-26: twenty-fifth hardware run (hw25): the jobs 4-7x faster, the renderer's FIFO walk now the limit; a stop in play, in a job chain

hw25 (85532835). work/hw25. "Started out very slow, improved as I rolled up tutorial's objects. It froze at the end
again."

**Frame rate:** 1-2.4 a second at the start of play (140-150 s; the main thread once waited over 6 s on its render
thread there), then 5-10 (flips 1800 -> 2979 by ~310 s), and stopped at flip 2979.

**The jobs** (approximate floats, the MFC lookup cache, tail calls: 3 transfers a job now): image 5 1.3-2.7 ms a job
(8-11 in hw24), image 2 0.36-0.45 (3.3), image 8 0.5-0.6 (2.9), image 7 0.2 (0.7); ~3.9 s of job time per 10 s (~14).

**The limit moved to the renderer:** the main thread 49-60% in its render thread's semaphore (0x2CBFC), the render
thread (t11) 82-91% polling its label (0x36B654), so waiting for the FIFO walk to reach it; the heartbeat found the
renderer in the walk 12 times of 15. The Vulkan side (recording 5.6 s, submits 1.4 s per 600 flips) is ~12 ms of a
145 ms frame, the GPU ~29 ms: the walk's own work is the rest. On the PC (work/run/fe26pc, the new report) the walk
is ~25% of the wall at ~450 draws a flip: vertex fetch ~30% of it, the backend's draw ~25%, method parsing ~25%,
program and pipeline ~13%, textures ~8% -- ~10 us a draw, at the console's usual 10-15x some 40-75 ms a frame.

**The stop:** the main thread's last calls were the kick of its render thread (sem post at 0x2CE54) and
cellSpursRunJobChain (from 0x3D7190), its render thread idle waiting for the next kick; the walk's every-1000 log
stopped at walk 78000. So the main thread is inside a job chain walk that never returns (SPURS_JC_SYNC walks on the
caller). hw24 stopped at the same place. Not found yet which command: a SYNC waiting for the jobs sent off, a list,
a guard or a job.

**Changed for hw26:**
- **The walk timed** (rsx_draw_engine.c rsx_draw_engine_time_report, every 600 flips: "[rsx engine] flips N: the FIFO
  walk ... its draws: vertex fetch, program and pipeline, textures, the backend's draw, the rest; outside draws"), by
  the timebase (mftb) on the console.
- **Vertex fetch in VMX on the console** (rsx_vertex_compact.c): an element's bytes loaded into a vector register
  (a second block only where it spans one), four lanes converted at once, the defaults by a select, one aligned store
  -- no integer-to-float move through memory per component. work/vmx/vfetch_test.c (qemu): 19.2 million checks,
  floats, halves and integers bit-exact, the normalised forms within 1 ulp.
- **Constants:** only the slots written since the last draw are copied into the engine's block (rsx_dispatch's dirty
  range; all 468 every draw before), and the Vulkan backend gathers the program's from that block in Xenos mode
  instead of copying it again (7.5 KB a draw each).
- **Hashes for 32-bit hosts:** the fragment program's structural hash by words (a quarter of the 64-bit multiplies)
  and memoized while its bytes are unchanged; the vertex dedupe table's slot by a 32-bit mix; texture change checks in
  two 32-bit FNV lanes. All runtime-only keys (the shader pack is keyed by the shader text).
- **Each texture unit's state decoded once a draw** in the pipeline lookup (three times before).
- **A stuck job chain names itself** (cellSpurs.c): each runner's job and since when, each walk's chain and command;
  a SYNC's or a list's wait in 1 s slices, the state logged past 3 s; the console's heartbeat calls cellSpurs_watch
  every second ("[cellSpurs] watch ...").
- PC: work/pad_roll.txt (the menu presses, the last START dropped) with PAD_STICK holding both sticks up from 76 s.

**Checked:** PC tutorial frames right (fe26pc, wd26pc: no watch lines in play); the test host 240 s clean (hw26q1,
~4,180 flips). **Staged:** XEX (SHA-1 267C73EC...; work/hw26_f360.xex); patches 0003, 0006, 0007 regenerated (rsx_dispatch.c/.h,
rsx_fp_decompiler.c and rsx_vertex_compact.c join 0007; all ten reverse-apply, every changed file in one).

## 2026-11-26: twenty-fourth hardware run (hw24): the GPU as planned, the jobs 4x slower side by side; a hang in play

(hw25's changes below: the MFC lookup cache, semaphore waits in slices, approximate SPU floats, shufb, GCC tail calls.)

hw24 (1CFA795E). work/hw24. The game stopped in play (flip 1903, ~205 s; not the tutorial's end: the end of the log)
and was left through the guide.

**Frame rate:** ~7 a second in play (flips 1421 -> 1845 over 140-200 s, with captures), no faster than hw22.

**The GPU did what was planned:** vulkan4xenon's pass trace, a frame ~30 ms: the first two-colour pass takes target
62's clear as its load op (9.2 ms, 397 draws), the 640x360 passes 0.45 ms without their loads (from 0.52), target 64's
pass 3.6 (3.9), the display buffer's 1.8 (2.0); 601 clears held per 600 flips, every one a pass's clear.

**The jobs are the limit, and slower side by side:** image 5 8.2-11.5 ms a job on the three workers (2.4 on the walker
alone in hw22), image 2 3.0-3.6 ms on every runner, the walker too (0.44 in hw20, no workers), image 8 2.8-3.1
(0.58). ~14 s of job time per 10 s; the main thread 56-78% in the job chain's call, waiting for the workers. Not core
sharing alone (that would be ~2x, and the walker shares its core with a worker only on 1). Every MFC channel access
(several a DMA, by the sound engine ~54,000 DMAs a second and every job) took the MFC registry's reader-writer lock
(spu_channels.c mfc_for), which on xsdk is a pthread mutex taken twice plus a condition broadcast on each unlock: the
lock's lines moving between three cores, and a worker at priority -2 preempted while holding its mutex stalls every
other SPU thread. The lookup cache that skips it is default-off upstream ("under 1% of a thread" on the PC in hw22).
Also seen: 466 transfers through the drain a job (image 5) against the PC's 3, as SPU_DIRECT's tail calls need
clang's musttail and the console's GCC takes the trampoline; ~1-2% of a job.

**The hang:** the main thread waits in its render thread's semaphore (0x2CBF8, obj+5872), the render thread in the
main thread's (0x2CD2C, obj+5864), and neither returned again. The game posts each before it waits for the other at
every one of its five kick/finish pairs (0x14400...), and the render thread's exit path posts too, so its own logic
balances; the semaphores' code (count under the mutex, a condition wait in a loop) and xsdk's condition variables
read right. Not found yet.

**Changed for hw25:**
- **SPU_MFC_LOOKUP_CACHE=1** (f360_defaults.h, every build): each SPU thread finds its MFC engine through its own last
  hit. PC tutorial normal (work/run/mfc25pc).
- **Unbounded semaphore waits in 2 s slices** (sys_semaphore.c, the pthread path: console and test host), the count
  checked after each: a lost wake-up costs a slice and is logged ("a post's wake-up never came"), a wait past 6 s logs
  its count (once a semaphore: idle workers wait for minutes), and a post refused at its maximum logs its thread.
  sys_semaphore.c joins patch 0006.

- **Approximate SPU floats on the console** (spu_helpers_vmx.h `SPU_VMX_APPROX_FLOAT`, on for the console's lifted
  SPU code in console/CMakeLists.txt; `-DF360_SPU_EXACT_FLOAT=ON` builds the exact forms): fa/fs/fm/fma/fms/fnms one
  VMX instruction each, the compares the host's, frest/frsqest the VMX estimate and one Newton step (a zero gives the
  largest float), fi passing it on -- RPCS3's default ("approximate xfloat"). The exact forms cost 10-25 instructions
  and a branch to an out-of-line fix-up each, and GCC spilled the vector registers around those calls: image 5's hot
  function (0xB78) compiled to 2,306 instructions and its loop to ~700 a pass, now 549 and ~120. Console code: image 2
  855 -> 253 KB, image 8 181 -> 99, image 7 119 -> 61, image 5 119 -> 91, the sound engine 1.85 -> 1.38 MB.
  work/vmx/spu_vmxa_test.c (qemu): 17.6 million checks, fa/fs/fm within 1 ulp of the exact forms, the fused ones and
  the compares equal, a reciprocal step 1 ulp and a reciprocal square root step 2. PC (`tools\build_pc.cmd approx`,
  SSE forms, SPU sources only; the plain build is exact): image 5 0.23 -> 0.08 ms a job; the tutorial rolls, the
  katamari meets the wall and "Roll up & over" lights (work/run/roll_apx, sticks held by PAD_STICK).
- **shufb** looks its special selectors up by the high nibble (one table, two splat immediates) instead of three
  compares against constants loaded from memory; spu_vmx_test.c still bit-exact (8.47 million checks).
- **SPU_DIRECT's tail calls with GCC 15** (spu_context.h): the console's compiler has musttail (a plain branch in its
  32-bit ABI), so lifted transfers no longer return to the drain loop (hw24: 466 a job of image 5, each an emutls call
  and an indirect call). The test host's GCC 14 has none and keeps the trampoline.
- PC measuring: with `PS3_VERBOSE=0` (every job wrote two lines on the PC, 38 MB in two minutes, 13-20% of the
  threads in WriteFile; the console logs none). The trampoline costs the PC nothing (PS3_SPU_DIRECT=0: 0.23 ms either
  way), so the PC can't rank Xenon costs: the console's compiled code (objdump of build-xsdk's objects) can.

**Checked:** PC tutorial with the lookup cache (mfc25pc) and with approximate floats (apx25pc, roll_apx); the test host
240 s clean twice with 3 workers (hw25q1, hw25q2 with the floats: ~4,140 flips, from ~3,860).
**Staged:** XEX (SHA-1 85532835...; work/hw25_f360.xex); patches 0006 and 0007 regenerated (all ten reverse-apply,
every changed file in one).

## 2026-11-25: hw24 staged (hw23 not run): the colour clear held, loads skipped, no present blit, a third worker

**What hw22's own logs said, read again:**
- **vulkan4xenon's pass trace** (V4X_PROFILE, "vulkan4xenon: profile, pass N: ... GPU N us", one present's passes):
  a game frame's passes take ~31.9 ms of GPU. The two tiled two-colour passes 9.7 and 7.1 ms; four one-draw 1280x720
  passes 1.8, 2.1, 3.9 and 2.0 (each drawing its target back in first); three 640x360 passes ~0.5; the depth read
  0.9; the present 0.6-0.8, twice a frame (keep-alives). The vk_gt timer's ~40 ms has waits in it: its TOP_OF_PIPE
  stamps don't wait for the passes before them.
- **The renderer's replay:** command type 16 (vkCmdClearColorImage) took 1.8 ms of vkQueueSubmit a present. vulkan4xenon
  clears a colour image on the CPU, every texel through write-combined memory, after waiting for the GPU to be done
  with it (its transfer.c v4x_transfer_clear): the game's one colour clear a frame (the scene's first target, just
  before its first pass) made each frame's submission wait for the GPU. Type 12 (copies out, 4.2 ms a present) was
  F360_CAPTURE's reads in that window alone.
- **The jobs' kinds** (PC, F360_PRESENT_SLEEP_MS=100 from flip 4300, work/run/slow24b): images 1, 2, 7 and 8 ran as
  many a flip at 10 flips a second as at 31; images 4, 5 and 9 as many a second. The game paces play to two vblanks
  (0x36B690 waits until its vblank count reaches its r4; the PC plays at 31 flips a second and runs the menus at
  62.5): 30 frames a second is its own rate, one game step a frame.
- **Images 2 and 8** were 0.4-0.6 ms a job in hw17-hw20 and 2.0-2.2 in hw22, with the second worker on hardware
  thread 1 beside the game's threads.

**Changed for hw24:**
- **Colour clears held** (rsx_vulkan_backend.c vk_eng_clear_color, Xenos mode): the next pass that draws the target
  loads it as its clear (VK_LD_CLEAR; in a tiled pass the bands' resolves clear for free); a clear between two draws
  of an open pass is a vkCmdClearAttachments; anything else that uses the image (sampled by a draw, read back,
  written, copied, flipped) makes the image clear first. F360_HOLD_COLOR_CLEAR=0 turns it off.
- **Loads skipped** (VK_LD_DONT, vk_eng_first_draw_covers): a pass whose first draw is an opaque quad over the whole
  target (six vertices at most; no blending, alpha test, stencil, depth test or bounds; no discard; every channel;
  viewport and scissor the whole target) doesn't draw the target back. In the tutorial: the three 640x360 passes,
  target 64's one-draw pass and the display buffer's; the blended ones load. F360_DONTCARE=0 turns it off. A render
  pass for each set of load ops (vk_eng_render_pass_ld), compatible with the one the framebuffers and pipelines use.
- **Three job workers** on hardware threads 3, 4 and 1 (f360_defaults.h, rehost_xsdk.c k_job_hw), all at -2.
- **The present draws from the flipped surface** (vk_eng_present, F360_PRESENT_DIRECT): no blit into the present's
  own target first (on vulkan4xenon a pass of its own: a full-screen draw and a resolve). Where the surface isn't the
  present's size, frames are read back, or a capture wants the target stage, the blit as before; keep-alives show
  the last flip. =2 forces it on the PC. PC check: the present stage drawn this way is pixel for pixel the blitted
  target (work/run/pd24pc5, flips 3911/3912).
- The every-600-flips line counts held clears and skipped loads. A PC check, F360_DONTCARE_POISON=1: a skipped load
  clears to magenta instead and the target is read back after its pass.
- F360_CAPTURE: with no window the capture makes the drawn present itself (its stage was "set-up failed" on the PC),
  and the point before the last no longer ends the captures (hw22's console lost its last point).

**Checked:** PC: 7,089 poison checks in the tutorial, none with a pixel left (work/run/poison24); held clears 300-580
per 600 flips, all but a few at start-up taken as a pass's clear; frames right (work/run/ld24pc, flip 4800). PC
timings this session are not comparable (the machine was busy). The test host: 240 s clean with 3 workers (hw24q1,
~3,860 flips). **Staged:** XEX (SHA-1 1CFA795E...; work/hw24_f360.xex)
with the profiling vulkan4xenon; patch 0007 regenerated (all ten reverse-apply).

**The budget for 30 frames a second (33.3 ms), from hw22's measurements:**
- GPU: 31.9 ms of passes, less the keep-alive's present (0.6), the loads skipped (~0.9) and the blit (~0.4-0.5):
  ~30 ms. The clear's CPU fill no longer leaves the GPU idle in the middle of each frame's submission.
- The renderer: ~3.3 ms recording and ~3 ms of replay a frame once the clear's 1.8 ms a present (and its wait for the
  GPU) is gone.
- The main thread (hw22's last [time] window: 84 frames in 10 s, 119 ms each): the job chain 70.5 ms (images 5, 4
  and 9 ~53 of it, the lists' share and waits the rest), the flip wait 18.2, the render thread's semaphore 16.7, its
  own code 13.5. At 30: its code 13.5; image 9 ~1.7; images 5 and 4 on the workers (13.5 ms of a core's time a frame,
  time-driven); the lists (~24 ms of a core's time a frame at hw17-hw20's job times) split with three workers, each
  on a core with a busy thread (the renderer, the sound engine, the main thread's own core) and so near half speed:
  ~8-10 ms waited; the two renderer waits a few ms with the clear and the 16 ms tick gone. ~25-30 ms.
Both under 33.3 ms with ~10% to spare; a heavier stretch than hw22's traced frame would run past it.

## 2026-11-25: twenty-second hardware run (hw22): shaders 3x faster on the GPU; the main thread waits on the renderer

hw22 (50208682: the optimised bundle, the new placement, the 1 ms renderer loop, stereo output). work/hw22.

**The GPU:** the two-colour 3D passes 30.2 -> 9.9 ms and 20.8 -> 8.8 ms; ~40 ms of GPU a game frame (from ~75-98);
vulkan4xenon's GPU time 15.9-19.9 ms a present (from 40.8). The GPU isn't the limit any more.

**The frame:** 6.8-10 game frames a second ([time]), ~82 ms frames in the V4X timeline's stretch. The renderer is idle
most of each frame. The main thread: the jobs 50-60%, the semaphore its render thread posts 14-26%, the flip wait
15-26%, its own code 9-11%. t11 ("Mode::Render::RenderThread", prio 1001) is the game's "finish": it writes label
128 and polls it with usleep(30) until the drain has parsed it, then posts the main thread; the flip completes at the
first 16 ms vblank tick after the drain reaches it. Both waits are the renderer's parse plus scheduling.

**The jobs:** images 2, 7 and 8 still ~4x their serial times (0.44 -> 2.2 ms), not on the PC. The workers' hardware
threads: 1 also holds the game's threads, t11 among them, and xsdk's docs say two threads at one priority on a hardware
thread take turns of 20 ms. On the PC, by runner: images 4, 5 and 9 ran on the main thread alone. The game sends them
as one-job lists and single JOBs, one or two a kick of the chain (SPURS_JC_TRACE window), and jc_run_list ran a list
under two jobs on the walker.

**The sound engine** (the PC with debug info, tools/build_pc.cmd prof, tools/thread_sample.py): its busy task thread
is ~70% in one routine, spu_func_0000BA90, and ~15% the reverb module; not a spin (the rest is a real wait in
ZwWaitForAlertByThreadId). The stereo-TV setting (PS3_AUDIO_OUT_CHANNELS=2) didn't change its load: the game still
opens an 8-channel port, and the work is per voice.

**Looked at and left:** the console log (~16 lines a second in play); compiler flags (-O2 -mcpu=cell); the MFC lookup
cache (under 1% of a thread); the trampoline's emutls (~3 transfers a job, merged lifts and direct calls); spirv-opt
before xsc (1-3%); the per-draw program and render-state hashing (diffuse, needs write tracking).

**Changed for hw23:**
- **Job workers at priority -2** (rehost_xsdk.c f360_thread_place): the game's threads preempt them.
- **Images 5 and 4 off the main thread** (cellSpurs.c `SPURS_JOB_ASYNC`, f360_defaults.h): a JOB or one-job list
  of those binaries goes to the workers' queue and the walk goes on, as the PS3's SPUs take a chain's jobs (its
  maxContention 5) while the PPU carries on; a SYNC/LWSYNC waits for them; lists go first on the workers. The game
  learns of their work through its event flags, which cellSpursEventFlagWait polls. The loader's item copies (image
  10) stay synchronous. PC: frames match, no flag wait blocked (work/run/ja23pc2).
- **A flip completes when presented** (rehost_main.c `F360_FLIP_AT_PRESENT`), not at the next 16 ms tick; the
  vblank count still ticks at 60 Hz for the game's pacing.
- **Keep-alive presents after 100 ms**, from 50.
- **SPU_JOBPROF** shows each image's binary, its transfers a job and its average by runner; SPURS_JC_TRACE takes
  `<from>:<count>` and names each JOB's binary.

**Checked:** PC frames (ja23pc2); the test host 240 s clean with 2 workers and the async jobs (hw23q2a, 4,121 flips,
the most yet). **Staged:** XEX (SHA-1 8D3D1188...), with the profiling vulkan4xenon; patches 0003, 0006, 0010
regenerated.

## 2026-11-25: twenty-first hardware run (hw21): a worker beside the sound engine; shaders 3.5x shorter

hw21 (A2F10619: 3 workers, no store clear, the DSP lifted, merged lifts, GPU pass times). work/hw21. The pictures are
right (flip 1650). No interpreter handoff. Not faster: only ~1200 flips logged, the main thread in the jobs 56-72%.

**The jobs:** image 9 0.15 -> 0.06 ms a job and image 4 0.73 -> 0.55 (no store clear), image 5 unchanged (2.4), but
image 2 0.44 -> 12.6 ms, image 8 0.57 -> 9.8, image 7 0.17 -> 2.1: a time slice, not slower code. The SPU threads
went to hardware threads 3-5 in turn, the job workers among them, and the sound engine's task (still ~97% of its
thread; on the PC "spu job" 77% of a core, ~54,000 DMAs a second: real work, not a spin) shared a hardware thread with
one worker. The walker waits for a list's last job.

**The main thread's waits, by caller:** sc 141 from 0x36B720 (10-22%): `do usleep(300) while (fn_36AB48())` in the
game's end-of-frame function 0x36B690, waiting for the last flip; sc 141 from 0x36B6B4 (1-10%): `while (count < n)
usleep(300)` there, its vblank pacing; sc 92 from 0x2CBFC (2-10%), t11's semaphore.

**GPU passes on the console** (flips 600-1200): the two two-colour 3D passes 30.2 ms (457 draws) and 20.8 ms (315
draws), ~66 us a draw (two bands); a one-draw 1280x720 pass ~2.5 ms (draw-back and resolve), a 320x180 one 0.27 ms.
The 48-key table filled with the loading screens' passes before the level's.

**Why the passes are slow: the shaders.** The bundle's fragment programs ran 85-267 Xenos instructions where the RSX
programs are ~10-40 (frag 0021: 37 RSX instructions, 8 fetches, 267 Xenos): nearly all `max rX, a, a` moves, zero
initialisers copied twice, each swizzle its own move. work/make_pack_hw10.sh built the bundle without xost's
optimiser; vulkan4xenon's tools/build_shaders.py has `--optimize` ("fewer instructions, the same results"; its own
runtime compiles with it on). With it: 3,044 -> 865 instructions for the 28 programs, frag 0021 267 -> 57, 0026
210 -> 46, 0007 185 -> 39. spirv-opt -O before xsc saved 1-3% (work/spvopt_test.sh): the moves are xsc's lowering.

**Changed for hw22:**
- **Bundle built with `--optimize`** (work/make_pack_hw22.sh; work/shaders/console_hw21 kept).
- **Thread placement** (rehost_xsdk.c f360_thread_place): every SPU thread on hardware thread 5; the job list
  workers a role of their own (F360_HW_JOB, cellSpurs.c jc_pool_worker) on 3 and 1; `SPURS_JOB_WORKERS=2`.
- **The renderer's loop sleeps 1 ms, from 4** (rehost_main.c frame_clock): the flip the main thread waits on and the
  labels are parsed sooner.
- **GPU pass report**: 160 keys, the 24 busiest by total time.

**Staged:** XEX (SHA-1 2AA12E06...), with the profiling vulkan4xenon; patches 0003, 0006, 0007 regenerated.

## 2026-11-23: twentieth hardware run (hw20): 1.5x; the jobs, the sound engine's interpreter, GPU pass times

hw20 played the training level with the depth clears held for the next pass. work/hw20.

**Faster:** 600 flips in 92.7 s (154 ms a flip; hw19 229, hw17 196), with more drawn a flip (584 draws); the game's
frames 6.1-7.4 a second (sc 92 count; hw19 ~4.4). vkQueueSubmit back to ~3.5 s a 600 flips, no replay waits for the
GPU, no slot waits. The GPU: ~40.8 ms a present over ~15 presents a second (flips and keep-alives), 63% busy, ~98 ms
a game frame. The captures show the outlines right.

**Where the main thread's frame goes now:** cellSpursRunJobChain (the jobs, run on it) 52-66%, the semaphore t11
posts 12-25%, usleep 10-25% (the caller wasn't recorded), its own code 7-10%. Jobs per 10 s: image 5 994 x 2.7 ms,
image 4 1463 x 0.75, image 1 5153 x 0.17, images 7, 8, 9 and 2 the rest: ~5.5 s. The sound engine's task still works
9.5-9.8 s of every 10 s on its SPU thread.

**Changed for hw21:**
- **SPU job lists on 3 workers** (f360_defaults.h `SPURS_JOB_WORKERS=3`, cellSpurs.c jc_run_list). The test host ran
  240 s clean with 2 workers twice since hw15 and with 3 (hw21q3w, 3690 flips; hw21q3k with the next change, 3707),
  verbose logging off, where hw12's runs had crashed.
- **No local store clear per job** (spu_context_init_keep_ls, spurs_job.c): the SPURS job manager doesn't clear an
  SPU's store between jobs, and clearing 256 KB was a fixed cost of each of ~10,600 jobs a 10 s. `SPU_JOB_CLEAR_LS=1`
  restores it. PC: 600 flips in 19-21 s from 24-26 s (with 3 workers too); frames match.
- **The sound engine's DSP lifted.** Its allocator (LS 0x14E20) and every DSP module of the table at LS 0x1AC60
  (COMP 0x7D70, DLAY 0x8800, DPL2 0x8B88, LHPF 0x8D98, MIX 0x8E98, MONO 0x8EF8, MUX 0x8F78, PTCH 0x8FF0, VOLP 0x91F8,
  REVB 0x93C8) are reached only through pointers the function finder can't follow, so every call ran in the SPU
  interpreter: the saturated thread and the distorted sound. Lifted as extra entries (pc/CMakeLists.txt
  `PS3RECOMP_SPU_EXTRA_FUNCS`, PS3RecompSPU.cmake passes them as `--extra-funcs`; work/spu_elf re-lifted, the other
  image byte-identical, the registry unchanged). The handoff log now names each address once (spu_channels.c); the
  first 8 handoffs, all the allocator, had hidden the rest. PC: no handoff left.
- **Lifted with merged chunks** (`--merge-chunks`: tools/lift_spu_jobs.py by default, pc/CMakeLists.txt
  `PS3RECOMP_SPU_MERGE_CHUNKS`): the function finder starts a "function" at every branch target, so every branch, each
  loop's back edge among them, went back to the trampoline for a lookup and an indirect call (its pointer emutls on
  xsdk). Merged, each run of chunks between call targets is one C function with gotos; every chunk stays registered.
  PC: image 5 0.22 -> 0.20 ms, image 4 0.06 -> 0.05 (the PC's trampoline is cheap; the console's isn't). Lifted C 1.6
  -> 2.6 MB for the jobs. ps3recomp's build_spu_workloads.py printed `extra entries` under `--merge-chunks` and failed
  without them (KeyError); fixed (patch 0007). Unmerged lifts kept in work/spu_jobs_unmerged_hw20 and
  work/spu_elf_unmerged_hw21.
- **GPU time per pass** (rsx_vulkan_backend.c vk_gt_*, asynchronous submission only, `F360_GPU_PASS_TIMES=0` off):
  a time stamp where each pass begins and before each submission, summed by place and shape, every 600 flips. PC
  frame: 13 passes, the two-colour 3D passes (465 and 316 draws) most of it.
- **Syscall time by caller** (rehost_glue.c `RH_SC_KEY`): the `[time]` lines name the guest caller of the three
  costliest syscalls a thread, to tell the main thread's usleep loop and semaphore wait apart.

**Checked:** PC frames match at each step (work/run/ls21pc, au21pc3, jp21merge, m21pc); the test host ran this tree
240 s clean (hw21q3m: 3 workers, merged lifts, 3803 flips, no interpreter handoff). **Staged:** XEX (SHA-1
A2F10619..., 10.3 MB with the merged lifts), with the profiling vulkan4xenon; patches 0005-0007 regenerated.

**For 30 frames a second** (33 ms): hw20's frame was 154 ms, the main thread's jobs ~85 ms of it and the GPU ~98 ms
a game frame. Next: the GPU pass times (is a pass's time its draw count?), the main thread's waits by caller, and
the jobs' time with workers.

## 2026-11-23: nineteenth hardware run (hw19): the overlap works, a depth clear ate it

hw19 played the training level with the depth read on the GPU and asynchronous submission. work/hw19.

**What worked:** every batch went out without a wait (600 a 600 flips, one a frame), no slot wait ever blocked (0.0 s),
one depth conversion a frame, no depth read through guest memory. The captures (flips 1800, 2000) show the outlines
on the katamari's objects, the Prince and the floor pieces as the PC draws them. Free memory stayed fine.

**What ate the gain:** vkQueueSubmit went from 3.5 s to 59.5 s per 600 flips (137.6 s, ~229 ms a flip). vulkan4xenon's
profile: "the replay's waits for the GPU ... for what a submission used", 36 ms a present, and command type 26
(`COMMAND_CLEAR_DEPTH_IMAGE`, src/objects.h) 42.7 ms a present, once a present. A depth image made to be sampled takes
`vkCmdClearDepthStencilImage` on the CPU at replay, every word of its memory, after the GPU is done with it
(vulkan4xenon docs/SUPPORT.md, Images); hw18's depth wasn't sampled, so its clear was a value kept for the next pass.
The game clears its depth once a frame, so each frame's submission blocked ~100 ms waiting out the batch in flight
and filling 3.7 MB. Timeline: a ~100 ms submit, then ~108 ms waiting for the game's next frame. The main thread: SPU
jobs ~39%, the semaphore t11 posts ~45%, usleep ~10%, its own code ~6%, ~4.5 game frames a second.

**Fixed:** in Xenos mode every clear of a sampled depth image is held for the next pass with it, which clears it with
vkCmdClearAttachments on the GPU (the path partial clears already took). A depth read while its clear is still held
would see the old depth; that's logged once (`a depth read while its clear waits for a pass`), and the PC route never
does it. PC frame at flip 5400 matches (work/run/hc19pc).

**Still missing on the console:** fragment 60A4C1E1E434CCBF and vertex AC119471EF656525 again, plus vertex programs
4F47B7E0334A1F17 and 6CA24995969EA5E5 (new in hw19); none in a PC cache.

**Staged:** XEX (SHA-1 48663435...), with the profiling vulkan4xenon; patch 0007 regenerated; shader pack unchanged.

## 2026-11-23: eighteenth hardware run (hw18): the renderer waits; depth read on the GPU, submissions overlap

hw18 played the training level with the profiling vulkan4xenon. work/hw18.

**Where a game frame (~175 ms) goes, from vulkan4xenon's timeline:** the renderer waited on fences for 53.5 + 27.8 +
~3 ms (the frame's batch, a flush in its middle, the present's two submissions) and spent ~7 ms in vkQueueSubmit; the
GPU was idle while the renderer parsed and recorded. The main thread waits ~half its frame for a label the renderer
writes when it parses it, so it waited for those fence waits too. Keep-alive presents (every 50 ms without a flip)
ran between flips: 1114 against 1568 flips.

**The mid-frame flush was the game's depth read** (PC log, `depth read through guest memory`): once a frame the game
samples its Z24S8 1280x720 zeta as a linear A8R8G8B8 texture with the zeta still bound (an outline pass). The Vulkan
backend had no `depth_as_color`, so the engine flushed, waited, read the depth back and stored it to guest memory; on
the console that readback is D32-only, so the read also found stale bytes.

**Changed (patch 0007):**
- `vk_eng_depth_as_color` (Xenos mode): the open pass ends, the depth goes to a sampled layout (vulkan4xenon resolves
  it out of eDRAM at that barrier), and a pass draws its texels into an RGBA8 target: R = depth bits 15..8, G = 7..0,
  B = 0, A = 23..16, in whole-vector float arithmetic (xost has no bitwise operations). In command order, no wait. One
  target a depth, refilled; the engine keeps the handle when the same one comes back.
- Depth targets are made sampled in Xenos mode and rest in `DEPTH_STENCIL_ATTACHMENT_OPTIMAL` (render passes, creation,
  clears through `TRANSFER_DST`), since vulkan4xenon resolves a sampled depth at the end of every pass that leaves it
  GENERAL, and 7 of a frame's 13 passes keep the zeta (work/run/mrt12pc).
- **Asynchronous submission** (`F360_VK_ASYNC=0` turns it off): two batch slots (command buffer, fence, rings,
  descriptor pool). The draw cap, a full ring and the present submit without waiting and switch slots, waiting only
  for the slot's previous batch; anything that needs all work done (destroys, readbacks, the engine's own sync) waits
  for both. The present draws the window's image in its own submission and doesn't wait; it is finished at the next
  present, and a keep-alive is skipped while the GPU still has the last present. Rings for a whole frame (12+4+2+4 MB
  a slot, 44 MB for both, where one slot took 20; hw18 had 98 MB free) and up to 1024 draws a batch: the index ring had
  ended the batch at 547 of the tutorial's ~805 draws a frame (work/run/ring19pc).

**Checked on the PC** (Xenos mode, same route): no depth read goes through guest memory (355 conversions per 600
flips, one a frame); one submission a frame where there were three; the frame at flip 5400 matches the guest-memory
path (work/run/dc19cap, dc19old, as19pc). The PC's pace is unchanged (its GPU is fast; the console is the test).
The window present itself runs only on the console (PC runs have no Vulkan window).

**Not yet:** the two programs hw17 and hw18 missed (fragment 60A4C1E1E434CCBF, vertex AC119471EF656525, ~165 s into
play) are in no PC cache; the PC route doesn't reach them.

**Staged:** XEX (SHA-1 73E64A15...), with the profiling vulkan4xenon; shader pack 28 programs (work/make_pack_hw19.sh,
+ the depth conversion's from work/shaders/xspirv6).

## 2026-11-23: seventeenth hardware run (hw17): where the frame goes

61321EB8: the training level froze while loading twice, at different points; the third load played for a few
minutes. Only the third run's log survived (each boot overwrote f360.log and f360_watch.txt). work/hw17.

**`[time]`, every 10 s in the level** (window shares):
- t1, the main thread: inside cellSpursRunJobChain (the SPU jobs) 37-43%, in a blocking syscall 50-60%, its own
  code 3-8%. Its syscall table had filled with boot-time calls, so the blocking one isn't named; the main thread posts
  sc 94 (semaphore) once a frame (x51 per 10 s, with ~5 flips a second).
- t11 waits on that semaphore once a frame (sc 92 x51) and then polls a GCM label with usleep (sc 141, 90% of its
  time): the game's "GPU done" watcher. So about half the main thread's frame is waiting for the RSX side.
- The sound engine (taskset 10071900) works 9.5-9.8 s of every 10 s: saturated (the distorted, repeating sound).
- t7 sits in cellSpursQueuePopBody 94%, t10 (mixer) and t6 in event-queue waits, t0 (ATRAC decoder) in a cond wait.

**The renderer** (flips 1200-1800, gameplay): 600 flips in 117.8 s (196 ms a frame), 275,401 draws (459 a frame) in
7,034 passes (11.7) and 1,200 submissions (2); recording draws 3.9 s, submits and waits 52.5 s (87 ms a frame).
vulkan4xenon replays the recorded commands into the GPU's ring at vkQueueSubmit, on the renderer thread, and every
vk_submit_and_wait then waits for its fence: no CPU/GPU overlap, and the label the main thread waits on comes after.

**For the next run:**
- the backend's flips line splits every submission into vkQueueSubmit (vulkan4xenon's replay, CPU) and fence waits
  (GPU); vulkan4xenon is linked as its V4X_PROFILE=1 build (build_console.sh `V4X_PROFILE=1`, build-profile/), which
  logs the replay's stages, the GPU's time and its waits every 10 s;
- the accounting tables hold 40 imports and 24 syscalls a thread;
- the last run's log and watch file are kept as f360.prev.log and f360_watch.prev.txt (xsdk patch 0007 renames the
  log in xsdk_log_open before creating it; f360_watch.c the watch file), so a freeze survives one reboot.

**Staged:** XEX (SHA-1 15396DF8...), with the profiling vulkan4xenon; patches 0006 and 0007 regenerated.

## 2026-11-23: sixteenth hardware run (hw16): the VMX SPU helpers on hardware

The user's run of FDCC0322 into the tutorial level; game audio distorted and repeating, movie audio fine. Logs and
captures in work/hw16 (hashes checked, then deleted from the USB).
- Every host thread's stack is 16-aligned (the new `stack % 16 = 0` lines).
- SPU jobs per `[jobprof]`: image 5 2.64 ms (hw14: 12.6), image 4 0.62 (5.1), image 1 0.16 (0.62), image 9 0.14:
  3.1 s of every 10 s in jobs (hw14: 8.2). The level: 269 flips from 130 to 190 s, ~4.5 a second (hw14: ~2.2).
  The renderer's flips 600-1200: 84.2 s (hw14: 103), submits and waits 19.3 s.
- Threads (watch file): t1, the main thread, runs the job chains and also waits in cellSpursEventFlagWait (38,150
  semaphore waits); t11 polls a GCM label with usleep (145,511 sleeps); t10 is the sound mixer.
- The sound engine is a SPURS task (taskset 0x10071900, image 414828186) on a host thread of its own. Its rounds
  between WAIT_SIGNALs were ~3 ms and ~130 ms in turn while booting (ran= lines); part of it runs in the SPU
  interpreter (LS 0x14E30 isn't lifted: `[spu-smc] microstep ... handing to the interpreter`). The distorted,
  repeating sound is that engine falling behind; not chased (the user's priority is the game's frame rate).
- About half of each ~220 ms frame was unaccounted for. **Added for the next run:** `[time]` lines every 10 s
  (rehost_main.c time_report): for each guest thread, the share of the window inside imports (the four costliest
  NIDs with call counts) and syscalls (the two costliest), and the rest as game code; then each SPURS taskset's
  work between waits. Timebase ticks counted at rh_hle_entry/rh_sc_entry (outermost calls), and at
  spu_taskset_wait_signal (f360_task_ran).

**Staged:** XEX (SHA-1 61321EB8...); patch 0006 regenerated.

## 2026-11-23: fifteenth hardware run (hw15): illegal instruction on boot

The 20:13 XEX (A3EACB87...) went back to the dashboard at the first SPU job (image 9, kfjob_00561F80): the fault
handler logged C000001D (illegal instruction) at 0x824FCEA0, `vsumsws` in spu_vmx_gb. The Xenon's VMX lacks
AltiVec's integer multiplies and sums -- the vmule/vmulo/vmsum/vsum forms, vmhaddshs, vmladduhm and the pixel packs:
the list xsdk's tools/xenia_scan.py carries as the instructions Xenia never implemented because no 360 code uses
them. The build had said so: xenia_scan rose from 561 to 716 flagged instructions; 650 were these, all in lifted
SPU code and the SPU interpreter (spu_step). qemu's POWER9 has them, so the qemu tests could not see it.
- mpy/mpyu/mpyh/mpyhh/mpyhhu/mpys/mpyi/mpyui/mpya/mpyhha/mpyhhau and fi's step * y: each 16 x 16 product is two
  products by 8-bit halves (below 2^24, exact in single precision): vcfux/vcfsx, vmaddfp, vctuxs/vctsxs. gb is an OR
  across the words, sumb byte-pair adds. spu_vmx_test.c: still bit-exact against the scalar forms.
- tools/xsdk/build_console.sh now scans the console binary for that set and deletes f360.xex if any is there
  (`xenon_vmx_check`). This build: none; xenia_scan 85 (ordinary instructions Xenia skips).

**Staged:** XEX (SHA-1 FDCC0322...); patch 0006 regenerated.

## 2026-11-22: fourteenth hardware run (hw14), and the SPU helpers in VMX

The user's run of the 17:27 XEX (D6C9FBF0...): graphics accurate, menus fast, gameplay slow; movies skipped. Logs,
captures and the console's shader_misses.txt in work/hw14 (hashes checked, then deleted from the USB; the misses
file stays there). The boot log has the RSX patch at "9 location tests and 1 loader range tests" and 49 record forms.

**Where a level's time goes** (beat lines 130-200 s: 154 flips in 70 s, ~2 a second): SPU jobs 8.2 s of every 10 s
(`[jobprof]`, all on the main thread): image 5 (kfjob_00547200) ~32 a second at 12.6 ms, image 4 (00541900) ~49 at
5.1 ms, image 1 (00538D80) ~188 at 0.62 ms. The renderer's submits and waits were 17.8 s of flips 600-1200 (103 s).

**Why the jobs were slow.** spu_helpers.h has SSE/AVX2/NEON forms and plain C on PowerPC. A u128 is a union of
arrays (8-byte aligned), so each lifted instruction moved its operands through the stack in 64-bit halves and read
them back as words -- a load-hit-store (~40 cycles on Xenon) per lane -- and fa/fm/fma went lane by lane through
the FPU (more load-hit-stores). Image 5's hot loop (func 0xC84, 25 SPU instructions) was 915 PowerPC instructions
and 20 calls.

**The VMX helpers** (runtime/spu/spu_helpers_vmx.h, patch 0006):
- u128 gets a `__vector unsigned int _v` view on big-endian AltiVec hosts (ps3types.h `PS3_U128_VMX`): 16-byte
  aligned, one lvx/stvx. On big endian the bytes are already in SPU order, so ~110 helpers are 1-6 VMX instructions
  (shufb = vperm + the 0x80/0xC0/0xE0 selectors; cg/bg = vaddcuw/vsubcuw; variable byte shifts stay in vector
  registers; fi/frest/frsqest are bit-field work with vperm tables). Each is spu_vmx_<name>, the lifted code's names
  are redirected by macro; clz, the int/float conversions and double precision keep the scalar forms.
- The local store is also an array of vectors inside the context (spu_context.h `ls_vec`): through the ctx->ls
  pointer every LS store "may alias" ctx->gpr[], and GCC reloaded each register it had just written
  (work/vmx/exp2.c vs exp3.c). Only a raw SPU repoints ctx->ls (spu_raw.c now warns); this game makes none. The LS
  debug probes (SPU_LS_LOWREAD and friends) are not in the VMX accessors.
- Floats: fa/fs/fm exact (the NEON method: one error term says whether round-to-nearest went away from zero; lanes it
  can't vouch for -- extended range, overflow, tiny terms -- take the scalar exact path). fma/fms/fnms are vmaddfp,
  rounded to nearest: the SPU truncates, so ~23% of fused results are one step larger in magnitude (VMX has no double
  precision to do it exactly). The PC stays exact.
- Heap contexts are 16-byte aligned (spu_context_alloc; xsdk's malloc gives 8). Host thread stacks are 16-aligned on
  the console (the renderer's and xsdk's shader compiler's vector spills have worked on hardware); the thread
  placement log now prints each thread's stack % 16.
- work/vmx/spu_vmx_test.c (qemu, `-mcpu=cell`): every op against the scalar forms, 8.47 million checks with VMX
  denormals kept and flushed: all bit-exact except the fma family's designed one-step difference.
- The hot loop is now vector code (1,483 instructions with the cold fix-ups; no per-lane GPR traffic). GCC hoists
  the loop-invariant shufb masks and spills a few vectors: register pressure is the next thing to look at.
- The qemu host builds with `-mcpu=cell` now (console/CMakeLists.txt), so it runs the same VMX paths: hw15q1 ran
  240 s into the level, exit 0, 2,543 flips (the scalar build's hw14q1: 1,935); jobs on qemu image 5 2.4 ms, image 4
  0.63, image 1 0.12.

**Not done:** the trampoline's thread-local write per lifted cross-function branch (an emutls call on xsdk; GCC has
no musttail, so every branch out of a function goes through the drain loop); the JOBLIST worker pool (still off: the
qemu crash with verbose logging off, hw12q6/q7, died before its time limit); the renderer's waits; one fragment
program missing from the shader pack (shader_misses.txt, 60A4C1E1E434CCBF: draws nothing).

**Staged:** XEX 20:13 (SHA-1 A3EACB87...); EBOOT.elf, rehost.bin and disc unchanged. Patches 0006 (+spurs_policy.c,
+spu_helpers_vmx.h) and 0009 regenerated; all ten reverse-apply.

## 2026-11-22: thirteenth hardware run (hw13): the game's own VRAM test sent textures and vertex arrays to main memory

The user's run of the 14:03 XEX (26472490...). Logs, watch file and 15 captures in work/hw13 (hashes checked, then
deleted from the USB).

**vulkan4xenon is right.** The boot card's DXT check passed at all three sizes: every block read back as written and
every texel sampled right (525,312 of 525,312 at 864x608), none matching the byte-swapped decode.

**The textures were wrong in guest memory.** `[texhash]` against the PC's (tex12pc), per offset, format and size:
65 of the 68 file textures that differ were bound on the console as **main** memory (format word location 2) where
the PC binds the same offsets as local; 2 match, 1 is a render target. Many were all zero. The game picks the
location itself, beside each cellGcmAddressToOffset call: `cmplw addr,0xBFFFFFFF; bgt` = local (0x370B74, 0x4A6E78
and seven more in its texture and vertex-array binders; work/besweep/a2o*.sh). RSX local memory is at 0xC0000000 on
the PS3 and the PC, and at 0x20000000 on the console (vm.h: the title's 4 KB space ends at 0x2FFF0000), so on the
console every texture and vertex array went to the RSX as main memory at its local offset, and the renderer read
whatever IO-mapped main memory sat there: the garbled and blank textures, and most likely the black ground and the
missing Prince (vertex arrays). The file loader asks the same question another way (0x1A91E0:
`dst + 0x40000000 <= 0x0FFFFFFF`) to inflate a local-memory destination into a buffer and copy it over (the PC's
write watch: inflate 0x3ED4E8 into 0x11F22470, then memcpy 0x43BBF4 into 0xC3480000); the console took the direct
path. qemu never showed it: the linux64 host keeps local memory at 0xC0000000.
- Fix (rehost_xsdk.c `rh_platform_patch`): the 9 `lis rA,0xBFFF` (+ `ori rA,rA,0xFFFF`) become 0x1FFF (everything the
  guest has below 0x20000000 is main memory, stacks and the HLE window), and the loader's `addis +0x4000` becomes
  -0x2000. Checked offline over the EBOOT (work/besweep/scan_rsx.sh): exactly those 9 and 1; the 0xBFFFFFE4 at
  0x415A18 is left. Nothing else tests 0xC0000000 (no `lis 0xC000`, no top-nibble test, no such constant in the
  lifted SPU jobs); 0x15EDB4's `xoris 0xC000` is a magic number. The boot logs the counts (9 and 1 expected).
- The platform scan now stops at the end of .text: over the whole segment it took 6,579 data words for record forms
  (hw13 logged 6,628; 49 are real). Harmless (the game reads its data at its own addresses, never in the pool) but
  106 KB of trampolines.

**Movies: 3 frames a second.** GetFrame decoded every frame due since its last call on the game's thread, then
converted the newest: 16.6 ms a decode, 13.2 ms a conversion, ~170 ms a call, so the game drew 3 frames a second and
each call had ~9 frames to catch up on (48 calls in 15.4 s, 453 decoded). Now one host thread per player decodes
against the movie's clock (cellSail.c `sail_decoder`, hardware thread 5 on the console) and converts a frame once it
has caught up (frames it is behind on are dropped unconverted, at least every 4th converted) into one of two host
pictures; GetFrame copies the newest into the game's next frame buffer. `F360_SAIL_SYNC=1` keeps the old way. PC
(mov13pc2, OPENING to the end): 1,888 calls in 61.4 s, 1,841 decoded, 1,822 converted, 1,711 shown; decode 1.9 ms,
convert 1.5 ms, copy 0.2 ms. On the console decode + convert is ~30 ms of the 33 ms frame: about one hardware thread.

**Renderer:** the title's flips 600-1200 took 34.4 s, 10.3 s of it in submits and waits.

qemu (hw14q1): lvlx 353 sites (the whole-segment scan had 356: 3 data words); both movies ran on the decoder thread.
hw14q1 (240 s, verbose) and hw14q2 (330 s, with a core) ran to their time limits (1,935 and 2,566 flips) and then
"crashed" with exit 139: the watchdog's end-of-run memory report (rehost_main.c `report_memory_use`) faulting on the
0xC0000000 region, while the main thread sat in an SPU job (image 5, spu_shufb), which is what the core's current
thread showed. The scan now skips pages it can't read (a pipe write gets EFAULT): hw14q3 exits 0 with every region
reported. Before calling a qemu 139 a crash, look for `[rehost] time limit` in its log.

**Staged:** XEX 17:27 (SHA-1 D6C9FBF0...); EBOOT.elf, rehost.bin and disc unchanged. ps3recomp patches 0006 (the
F360_WATCH_EA probes in spu_dma.h, ppu_fs.cpp), 0008 (movie thread) and 0010 (sys_fs.c probe) regenerated; all ten
reverse-apply.

## 2026-11-22: twelfth hardware run (hw12): DXT noise, SPU jobs 40-90x slower than the PC, the level's frame mapped

The user's run of the 12:31 XEX (DC6F2C04...): textures badly corrupted, the colour bars still showing at start-up,
the playfield reached but extremely slow, the ground black and the Prince missing; the katamari showed after a while
and could be rolled; left through the guide. Logs, watch file and 21 captures in work/hw12 (hashes checked, then
deleted from the USB).

**What the log showed**
- Memory on first touch now works: the self-test passed (read F360F360 FC6FFC6F), ~307 MB left to first touch, the
  level kept ~100 MB free; no allocation failed. `DXT textures: on`.
- Level: ~1,600 draws a second (250 in hw11) in ~10 passes and ~2 submissions a frame, at ~2 frames a second.
- The captures: every DXT texture is per-texel colour noise in the texture's own palette (the loading flower, the
  spinner, the Prince's face); flat-coloured parts and uncompressed art (fonts, sprites) are right.
- `[jobprof]` in the level: SPU jobs took 8.2 s of every 10 s (~410 ms of each ~500 ms frame), all on the main
  thread (SPURS_JC_SYNC).

**The textures: not the game's data.** `F360_TEX_LOG=2` (rsx_texture_layout.c `rsx_texture_hash_log`) hashes each
texture's guest bytes and decode once. The PC's draw engine and the big-endian test host (qemu; a backend that only
takes texture binds, `rsx_texlog_backend_install`) agree on all 100 textures both saw (hw12q1 vs tex12pc; only a
1280x720 render target differed), DXT1/3/5 included. vulkan4xenon's own DXT test is 8x8 (one tile); the game's are
up to 976x608 and mostly not powers of two. Its code (transfer.c `upload_blocks`, xsdk texture.c's whole-tile VMX
path, xsdk_tiled_2d from Xenia) reads right. So the next run settles it: the boot card now also runs a **DXT check**
(rsx_vulkan_backend.c `vk_dxt_check`): DXT3 at 864x608, 120x120 and 64x64 through the game's own texture path,
batched, its blocks read back (vulkan4xenon uploads whole tiles by one routine and reads blocks back by another) and
the texture drawn 1:1 by the present's pass and compared texel by texel, also against the decode with each 16-bit
word's bytes swapped. PC (with F360_VK_PRESENT_TEST): every block and every texel right at all three sizes. The
console also logs `[texhash]` lines, to compare with the PC's.

**The bars:** still checked and read back, then the target is cleared to black before any present.

**The slowness: SPU jobs.** PC per job (job12pc, SPU_JOBPROF): image 1 0.02 ms, 4 0.06, 5 0.22; console: 0.82, 5.5,
13.3: 40-90x. Causes found so far:
- spu_helpers.h has SSE4.1/AVX2/NEON paths for the vector and float ops, and plain scalar per-lane code on PowerPC
  (no __ALTIVEC__ path, though the console builds with -mcpu=cell). A VMX path for the hot helpers is the deep fix.
- Every SPU_THREAD_LOCAL (g_spu_trampoline_fn and others, read on each cross-function transfer) is emutls on xsdk.
- Each job moved ~1 MB: a 256 KB calloc'd store, a 256 KB stack context zeroed by spu_context_init, a copy between
  them and a 256 KB copy out afterwards. Small jobs (image 1: 110 a frame) were mostly this. Now (spurs_job.c) the
  working set is built straight in the stack context's store, and the copy out happens only once a title has polled
  the store (sys_spu_thread_read_LS): one 256 KB clear a job instead of four 256 KB passes. A context kept per thread
  on the heap was tried first and dropped while chasing the qemu crash below.
- **JOBLIST jobs in parallel** (cellSpurs.c `jc_run_list`, `SPURS_JOB_WORKERS=n`): a list's jobs on n workers and
  the walking thread, the walk going on once all have finished; each worker its own SPU number. The level's chains run
  65,970 jobs in lists to 8,530 single JOB commands (jctr12, SPURS_JC_TRACE), the per-frame lists of 13. PC with 3
  workers: frames 300-1200 match, the level plays. Built, and **off** on the console (SPURS_JOB_WORKERS=0 in
  f360_defaults.h): qemu with 2 workers crashed (exit 139, in job image 4, kfjob_00541900 func 0x1428, a store to
  the main thread's stack) in 2 of 3 runs. The same
  crash shows with no workers and every SPURS change of this round reverted, once verbose logging is off (hw12q7,
  ~150 s; cores read with gdb-multiarch after `ulimit -c unlimited` and `F360_NO_FAULT_HANDLER=1`), and never in
  serial runs with verbose logging (hw12q1 360 s, hw10q5 300 s). So it predates this round and depends on timing;
  the console didn't hit it in hw12 (214 s, 100 s in the level). It is the next thing to find, then the pool goes on.
- Renderer timing: the every-600-flips line now adds the time recording draws, in submits and waits, and in texture
  uploads. PC level: 1.0 s, 1.1 s and 0.1 s per 21 s.

**The level's frame, mapped on the PC** (`F360_PASS_LOG=<flip>`, `F360_SURF_DUMP=<flip>`): clear 62 and depth 63; the
3D scene into 62 and 64 at once (two 720p colours + 720p depth, 468 draws, nearly all writing both); three 640x360
blur passes; 62; 62+64 again (316 draws); the outline pass into 112 with its own 720p depth (13): white with black
edges, hw11's "white screens with outlines"; 64; a 320x180 pass; the UI into 64; the composite into the display
buffer. On vulkan4xenon the two-colour passes are past eDRAM and drawn in bands, but it keeps their depth whole at the
top of eDRAM (SUPPORT.md, tiled passes), so the later 3D pass finds it. The outline pass's own depth evicts it, and
the next pass (one draw into 64) is what loads it lost: hw12's one "depth attachment was loaded after eDRAM lost it".
So the black ground and the missing Prince aren't explained by depth: the next run's captures cover the level
(F360_CAPTURE to flip 2600).

**Movies:** the decode timing line now also prints when a movie is stopped (hw12's were skipped before its first).

**Staged:** XEX 14:03 (SHA-1 26472490...); EBOOT.elf, rehost.bin and disc unchanged. ps3recomp patches 0001, 0003,
0006, 0007, 0008 and 0009 regenerated (rsx_texture_layout.h joins 0009); all ten reverse-apply and every changed file
is in one. PC (fin12pc, Xenos mode, batching): frames 300-1200 match pdtest3, the level plays, the DXT check right at
all three sizes. Next run: the `DXT check` lines (vulkan4xenon or the data), the `[texhash]` lines against tex12pc's,
no bars on screen, the level captures (black ground, the Prince), the renderer timing and `[jobprof]` lines.

## 2026-11-22: eleventh hardware run (hw11): the first picture; pink textures, out of memory, a draw at a time

The user's run of the 22:54 XEX (CEBD5233...): the colour bars showed, then the game drew for the first time. The
movies played with the right colours but slowly; menus and the loading screen were white with solid pink shapes; the
tutorial's playfield wasn't visible and it ran extremely slowly, so the user left through the guide. Logs, watch file
and 21 captures in work/hw11 (hashes checked, then deleted from the USB).

**What the log showed**
- Boot card: both read-backs 8 of 8, and the bars on screen: the path to the display works. The game's first flip at
  5 s, its first draws at 27 s; every draw that reached the backend was drawn (no refusals, no vulkan4xenon "not
  supported" lines). Shader pack: no misses.
- 32-bit mode: the 49 record forms and the carry site (0x457C78) patched.
- `memory on first touch: self-test FAILED (1 demand commit)`, so everything was committed up front again.
- In the tutorial (from 108 s) memory ran out: free 1 MB, 52 `MmAllocatePhysicalMemoryEx(3801088 bytes) failed`,
  49 `vkAllocateMemory(image) failed`, 50 `sbrk ... 0xC0000017`.
- Speed: ~250 draws a second in the tutorial at 0.3 flips a second (~800 draws a frame, ~4 ms a draw); movies at
  14-17 flips a second with 4 draws a flip.

**The pink: every DXT texture was refused.** The magenta is the backend's 1x1 "nothing bound" image. vulkan4xenon
leaves `textureCompressionBC` false, as the feature also promises BC4 to BC7, and gives BC1 to BC3 their sampled
format features instead (its physical_device.c, SUPPORT.md's format table). The backend created a DXT texture only with
the feature, so on the console every DXT texture (the title's logo and copyright line, the loading flower, most of the
game) sampled magenta; the PC's GPU has the feature. Now `bc_ok` also comes from BC1/BC2/BC3's
`VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT`, and init logs `DXT textures: on`. The replay transcripts' 14 BC2 uploads hash the
same on x86-64 and ppc64 (bytes), so the data handed to vulkan4xenon is right on the console.

**Out of memory: a wrong constant in the self-test.** It stored 0xF360F360 XOR 0x0F0F0F0F and compared with 0xFF6FFF6F;
the XOR is 0xFC6FFC6F. The fault handler had committed the page on hardware and both stores landed (1 demand commit),
so memory on first touch works, but the failed check committed the game's 186 MB heap and the 110 MB of RSX spans whole
(free 81 MB at 3 s, 41 MB by 13 s). Fixed in rehost_xsdk.c; the beat line's "reserved to first touch" shows it.

**The speed: a render pass, a submission and a wait for every draw.** vulkan4xenon resolves a pass's colour out of
eDRAM at each pass's end, and every engine draw was its own pass and its own submit-and-wait (xsdk's fence wait looks
between 1 ms sleeps). Now, on the console (`VK_DRAW_BATCH=1` in f360_defaults.h):
- Batching (VK_DRAW_BATCH): up to 512 draws a submission, from rings of 8+2+2+8 MB in Xenos mode (64+16+32+64 MB
  elsewhere, most of the console's free memory). Uniform slices stay 256-aligned, which vulkan4xenon loads straight.
- **One render pass across draws** (rsx_vulkan_backend.c `s_ep`, `vk_eng_pass_close`): a batched draw whose render pass
  and framebuffer are the open pass's records into it, without the barriers; anything else recorded into the batch
  (a clear, an upload, a snapshot, a texture's layout barrier), the flush, and every fresh command buffer end it.
- A new texture's layout barrier joins the batch instead of a submission and wait of its own.
- The beat line adds `N passes, M submits`; the backend logs `flips N: the last 600 drew D draws in P batched passes
  and S submissions`. "last skip" no longer keeps the "buffers or descriptors" label after a draw that was drawn.
- PC check (sw3pc2, Xenos mode, batching, vk1's pad script, 90 s): frames 300-1200 match pdtest3 byte for byte, and
  the later frames (title, loading, RoboKing, the first level, pause menu) draw correctly by eye.

**Slow loading:** the SPU task on taskset 0x10071900 ran 740-1000 ms a round during the load (0-16 ms on the PC), but
it waits on a queue the game fills once a frame: its rounds are the frame time. The game loads a little a frame, so
the load followed the frame rate.

**Movies:** cellSail decodes against the clock and shows the newest frame, so a slow decoder makes the picture choppy
rather than slow. GetFrame now logs `[cellSail] video: N calls in T s, D decoded, S shown; decode X ms a frame,
convert Y ms` every 300 calls and at the end: on the next run it says whether pl_mpeg keeps up at 960x544 on Xenon.

**Staged:** XEX 12:31 (SHA-1 DC6F2C04...; the self-test now logs the two words it read); EBOOT.elf, rehost.bin and
disc unchanged. ps3recomp patches 0007 and 0008
regenerated; all ten reverse-apply and every changed file is in one. linux64 builds; qemu not rerun (the renderer,
rehost_xsdk.c and the defaults are console-only; cellSail gained timing lines). Next run: the title's logo and the
loading flower in colour, `DXT textures: on`, the self-test passing with ~300 MB reserved to first touch, the beat
line's passes and submits, the frame rate in the tutorial, and the movie's `video:` lines.

## 2026-11-21: a second sweep: why the screen has stayed black, and traps only the console has

The user asked for another sweep of xSDK and ps3recomp traps not yet considered, above all why every run has been
black while the audio played. Nothing has ever reached the console's screen: each run lost the picture at another
layer (the renderer's set-up hw01-02, the swapchain blit vulkan4xenon refuses hw03, the vblanks hw05, every draw
dropped by the `vm_base` check hw08, every vertex program read byte-swapped hw10, so every draw fell back to built-in
programs the shader pack lacks). In hw10 no draw reached vulkan4xenon at all.

**The picture, step by step**
- **The shader pack, end to end** (work/besweep/pack_check.sh, rsx_replay.c `-DPACK_CHECK`): each pipeline of the
  8-window capture rewritten for Xenos as the console's backend does, then looked up in the console's pack by its key:
  all 14 pipelines (28 programs) are in the pack, on x86-64 and on ppc64. With hw10's fix the game's own programs come
  through and the pack holds them.
- **Colour bars at start-up** (`F360_BOOT_CARD`, on in the console's defaults; rsx_vulkan_backend.c
  `rsx_vulkan_backend_boot_card`, called by init): the target the presents sample takes eight colour bars over a grey
  ramp before the game starts, and the keep-alive presents show them until the game's first flip (about 5 s in hw10).
  Two read-backs log which steps work (`boot card:` lines): the target after the upload, and the present's own pass
  drawn into an image of the swapchain's format, each bar's centre checked. PC (Xenos mode, `F360_VK_PRESENT_TEST`):
  8 of 8 in both. On the console: bars on the screen prove the present; both read-backs right and a black screen would
  put the loss after the drawn present (the swapchain's image to the display).
- **Draw counts in the beat line:** the draws that reached the Vulkan backend, those recorded for vulkan4xenon, and why
  the last one that wasn't stopped (no pipeline, vkCreateGraphicsPipelines, framebuffer, depth, ...).
- **A refusal found:** draws with no zeta of their target's size take a scratch depth, which was reused at any larger
  size; vulkan4xenon refuses a depth attachment of another size than the framebuffer (its render_pass.c,
  `subpass_images`), so every draw into a smaller target after a bigger one would have been lost. The PC run draws a
  320x180 target that way. Xenos mode now keeps a scratch depth per size (four).
- **Checked against vulkan4xenon's 75 refusal messages:** samplers (transparent-black border, no comparison,
  anisotropy, bias or mirror-clamp), copies (staging offsets 0), the set layout (two uniform blocks and 16 combined
  samplers, fragment only; the game samples no vertex textures), strides (256 bytes at most), topologies, dynamic state
  (depth bounds off), staging memory (type 1, cached and coherent). Each refusal is logged as `vulkan4xenon: not
  supported:`.
- **Batching** (`VK_DRAW_BATCH`) stays off: every draw is its own submission and wait, slow on the console once draws
  work. PC sw2pc4b (Xenos mode, `VK_DRAW_BATCH=1`, 90 s): up to 512 draws a submission, the captures at flips 150
  and 400 identical to the unbatched run's and the same at 800 (later frames drift with timing, as runs do). The next
  step once the console shows draws; untested on vulkan4xenon, so not in this run.

**32-bit mode, all of it** (qemu-ppc64 runs the re-hosted code in 64-bit mode; only the console runs it in 32)
- Record forms: work/besweep/record_forms.py over the whole .text: the game has 49 integer record forms (37 `subf.`, 12
  `addic.`), the ones patched since 11-18, and no others.
- Carries (taken from bit 32 in 32-bit mode): 662 producers (461 `subfic`, 185 `addze`, 15 `addic`, 1 `subfe`);
  work/besweep/carry_sites.py finds one whose carry is read: `addic r9,r0,-1; subfe r0,r9,r0` at 0x457C78, the
  64-bit `!=` of the game's script interpreter (its neighbours are `sld`/`srd`/`srad`/`cmpd` cases). On the console it
  compared the low words alone. `rh_platform_patch` now branches its `subfe` to `cntlzd; srdi 6; xori 1` (encodings
  checked against the assembler, the sequence run on qemu); the matcher finds exactly that site (carry_match.py). The
  rest are shift arithmetic, or `srawi`/`sradi` + `addze` division, whose carry is the same in both modes.
- No `dcbz` (the Cell zeroes 128 bytes, Xenon 32) and no timebase reads (79.8 against 49.875 MHz): the game times
  through syscalls.

**Memory on first touch and the kernel:** the kernel's own write into a reserved, uncommitted page fails the call
instead of faulting into `demand_commit`. Last round committed cellFs's and sys_fs's buffers, but left every other
fread into guest memory exposed: cellSail's movie headers, save data, fonts, game data, the image decoders. xsdk patch
0006 (src/file.c) calls a weak `xsdk_file_buffer_hook` with each read's and write's buffer, and rehost_xsdk.c's touches
a byte a page in the guest window (a read: a write-back could undo another thread's store). qemu and the PC can't show
this class: their memory is committed.

**Checks:** PC sw2pc1 and sw2pc3 (90 s, Xenos mode): the bars uploaded and read back 8 of 8, the same 32 pipeline
lines and captures as before, the 320x180 scratch-depth line. PC sw2pc2 (`F360_VK_PRESENT_TEST`): the drawn present 8
of 8. qemu not rerun: nothing this round changes the linux64 build's behaviour (the backend, rehost_xsdk.c and the
console defaults are console-only); linux64 builds.

**Staged:** XEX 22:54 (SHA-1 CEBD5233...), replacing last round's unrun 162DB7F1; EBOOT.elf, rehost.bin and disc
unchanged. ps3recomp patch 0007 regenerated (rsx_vulkan_backend.h joins it); all ten reverse-apply and every changed
file is in one. xsdk patch 0006 new. On the run: watch the screen in the first seconds for the bars; copy f360.log,
f360_watch.txt, the captures and shader_misses.txt.

## 2026-11-21: the sweep before the next console run (byte order, memory, threads, platform, runner, timing, ATRAC)

The user asked for a sweep of every class of problem met so far, before the next hardware run, and for ATRAC
streaming. What was checked, what was found, and what each finding changed:

**Byte order**
- **ps3recomp's own tests on both byte orders** (work/besweep/extract.py pulls the 36 portable C tests out of the Linux
  CI; run.sh builds each for x86-64 and ppc64 and runs the second under qemu). 32 behaved the same. The rest:
  - test_texture_layout and test_rsx_draw_engine wrote their expectations little-endian (host-order texel values, and
    vertex program words packed as bytes for the old `rd_le`): made byte-order neutral (rsx_test_programs.h,
    test_texture_layout.c). Both now pass on ppc64.
  - **test_win32_compat found a real bug:** win32_compat.h's `LARGE_INTEGER`/`ULARGE_INTEGER` put `LowPart` first on
    every host, so on a big-endian one it overlaid `QuadPart`'s high half: cellSaveData's file list reported each
    file's size << 32. Fixed (halves in memory order). Its other 8 are Linux-on-ppc64 thread-context and module-name
    features the console stubs.
  - test_spu_helpers writes `_u8[SPU_W(i)]` directly; the runtime routes every byte index through `SPU_B8` on a
    big-endian host. A test convention; the lifted SPU code is proven on qemu by the game.
- **The renderer on the game's own data** (work/besweep/rsx_replay.c, libs/video/rsx_replay_capture.h):
  `RSX_REPLAY_CAPTURE=<file>` records every input the draw engine takes on the PC (methods, display buffers, flips, tiles,
  2D-transfer coherence) and, inside `RSX_REPLAY_FLIPS` windows, the guest bytes behind each memory read, each content
  once. rsx_replay drives the engine with it against a recording backend that writes values, not bytes. A capture over
  8 windows of a 150 s run (823 MB, work/besweep/cap2.bin): 68 M methods, 7,375 draws, 14 pipelines, 17 uploads, every
  read inside the windows served. **x86-64 and ppc64 transcripts identical.** With hw10's old vertex-program read on
  ppc64, 34,979 lines differ: the replay would have found hw10's black screen on the PC.
- **The ATRAC3plus decoder** (third_party/at3_standalone) had FFmpeg's big-endian branch cut from intreadwrite.h:
  `AV_RB32` was a native read plus a swap, so its bit reader read every word swapped on a big-endian host
  (compat.h's `av_be2ne32` too). Fixed. work/besweep/at3_test.cpp decodes a game track (BGM.nub offset 0x18C4B0, the
  first stream's 2,345,128 bytes) on x86-64 and ppc64: 2,290 frames, 0 bad, the same sample hash.

**Memory layout**
- `vm_base` checks swept again over everything the console builds: hw08's sweep had missed runtime/ppu. cellFs's
  `fs_prefault` returned at once on the re-host, and `_sys_spu_image_import` too (unused). Fixed.
- **Memory on first touch:** the title had ~43 MB free before drawing anything; the game's 186 MB heap and 110 MB of
  RSX spans were committed whole, while qemu runs see ~87 MB of main memory ever written. Now `sys_memory_allocate`
  leaves big ranges reserved (vm.h `vm_commit_lazy`, no zeroing memset) and the fault handler commits each 64 KB where
  code first touches it; freed ranges are decommitted. The RSX spans are lazy too. That path had never fired on
  hardware, so `rh_memory_init` tests it first on a page of its own and otherwise commits everything as before (the
  log says which). Stacks and buffers the kernel reads or writes stay committed: cellFs and sys_fs reads and writes
  prefault their buffers. The beat lines show the MB left to first touch and the demand-commit count.

**Thread rules**
- The SPURS policy-module workers and kernel threads (CreateThread from the main thread) sat on hardware thread 0 with
  the game's main thread: now placed on 3-5 first thing (before any SPU run's setjmp).
- hw10's r13 rule checked for every setjmp in the XEX: the SPU runs' setjmps are on threads that never move.

**Console platform**
- The fault handler passed on any fault below 0x82000000 (hw10's change): a call through a null pointer faults at
  address 0 and was taken for the kernel's. Now only 0x80000000-0x81FFFFFF (kernel, XAM) is passed on.
- vulkan4xenon, against its source: all 92 Vulkan commands the backend calls exist; every image format it creates is
  in V4X's table; write-combined writes are memcpy (byte/aligned-word stores) or 64-bit stores at 16/256-aligned
  offsets; depth bounds stay off (V4X reports none); blending into a format V4X can't blend is turned off, not
  refused. Fixed: the vtable path's depth-only clear (V4X refuses one aspect alone and fails the whole command buffer),
  and a target over a larger zeta now draws with a scratch depth of its size in Xenos mode (V4X refuses a depth
  attachment of another size; the draw was lost). Depth readback and snapshots are D32-only and return 0 on D24S8.
- No game file is over 2 GB (the largest, kdp_ps3_os.DAT, is 717 MB); the game opens 5 files in 145 s.
- The shader pack, rebuilt from xspirv4 and this round's 240 s PC cache (xspirv5): still 27 programs, as the PC
  compiled none new from boot to the first level.

**Missing runner behaviour**
- **The console dropped every syscall result but r3** (rehost_glue.c `rh_sc_entry`): lv2 returns
  sys_event_queue_receive's whole event in r4-r7, and the game reads them straight after its sc. Every event loop on
  the console read stale registers. Found when the real ATRAC decoder went in: the sound engine's decoder server
  (0x412D78) dispatched a zero "handle" that matched an empty slot and called a null callback (qemu exit 139, caught
  under gdb). Now r3-r10 come back (both platforms' trampolines reload r3-r11 from the save area).
- Imports: the PC's `lv2_syscall` switch cases (352, 330, 337, 403/988) are all in the shared table too; no import
  handler returns anything past r4/f1.

**Timing**
- `PS3_PRIO_START=1` (f360_defaults.h, every build): a thread created at a higher priority runs until it blocks, as on
  lv2. Each sound stream's thread (prio 900) makes its decoder thread (prio 0) and polls its handle; the PC run shows no
  creator ever waited the 200 ms limit.
- `PS3_HLE_ERRTRACE=<n>` (ppu_hle.cpp, off by default): every import that returns a negative s32, with its thread. On
  the PC an s32 comes back zero-extended in the 64-bit register, so a guest compare on the whole register reads an
  error as success; the console and qemu sign-extend, as a PS3 does. This is how the sound streams' restarts were found.

**ATRAC streaming** (cellAtrac.c, patch 0010)
- The game streams every music and voice track (176,400 of ~2 MB handed over, then the rest), with the seven
  streaming imports all unresolved. Now implemented: GetStreamDataInfo/AddStreamData/GetVacantSize over the title's
  ring, a host image of the file the frames decode from (so the ring's wrap and loops need nothing special),
  -2/-3 "all stream data on memory" once the file is in, no trailer second buffer needed, GetInternalErrorInfo.
- **The console and qemu restarted every stream** (hw08's "tiny distorted sound effects with pauses"; ~600 starts in
  hw10's 145 s, 1,012 in a 300 s qemu run): their build linked ps3recomp's decoder stub, which fails every open, so
  cellAtracCreateDecoderExt failed and the game started again. The console now links the real decoder (as the PC).
- **Checked:** PC 240 s: the title track streamed 4 adds, 296 frames, 0 bad; the level track looped to the end of
  the run; the mix measures as music (spectral flatness 0.006-0.05, peaks ~0.3, from 30 s on).
  qemu (hw10q5, 300 s, big-endian): 2,568 flips (hw08q: 2,385), no fault, 2 streams instead of 1,012 starts, the title
  track 3 adds, 25 frames, 0 bad (stopped by the pad script's skip, as on the PC), the level track playing at the end.
  PC with PS3_PRIO_START (hw10pc2, 150 s): boots into the level, 346 frames 0 bad, no creator hit the 200 ms limit.

**Also:** cellL10n `SJISstoUCS2s` (28 calls) and `UCS2stoUTF8s` (2) were unresolved (the NID generator registers only
cell/sys/sce names): implemented against guest memory with a cp932 table (work/besweep/gen_sjis_table.py) and
registered by name. The chain-walk END line is rate-limited (hw10). build_console.sh records applied xsdk patches.
- **Staged:** XEX 22:19 build (SHA-1 162DB7F1...) on E:\Apps\forever360; EBOOT.elf, rehost.bin and disc unchanged. ps3recomp
  patches regenerated (0002, 0003, 0006, 0007, new 0010), all ten reverse-apply. Not run on hardware: first run checks the
  log for "memory on first touch: self-test passed", draws ("guest vp" pipelines -> ok), shader_misses.txt, and music.

## 2026-11-21: tenth hardware run (hw10): the watch caught the freeze (r13 after longjmp); every draw on built-ins

The user's run of the 21:58 XEX: black throughout; crackles at first, then the audio, the movie's sound, more
crackles, the game's own start sounds; then the Guide stopped answering and the console froze. Copied to work/hw10:
f360.log (3,778 lines, 145 s), f360_watch.txt, shader_misses.txt and the 21 captures.
- **The freeze (145 s):** the log's last lines are a `[fault]` the old logs never kept: a read of 0x0000000D at
  0x82610294 on hardware thread 1, r1 on a host stack, frames back to the kernel's thread start. addr2line:
  `ppu_host_thread_proc`'s "unwound out of sys_ppu_thread_exit" line; `__getreent()` had returned 1. Then "ending the
  title", no dashboard, and the watch's next record counts one exception passed on, C0000005 at 0x80077028 in the
  kernel; the watch's last record is 0.2 s later. So the whole console stopped (the watch stopped with the log).
- **Why:** setjmp saves r13, and on the console r13 is the processor control region of the hardware thread the code is
  on (xsdk thread.c; newlib's ppc setjmp stores r1, r2, r13-r31). `ppu_host_thread_proc` armed its exit jump
  (`setjmp(s_exit_jmp)`) on the creator's hardware thread, and the thread moved to hardware thread 1 only after, in
  `rh_thread_entry`. `sys_ppu_thread_exit`'s longjmp then gave the thread the creator's r13 on hardware thread 1:
  newlib's per-thread state (KeTlsGetValue reads through r13) came from another processor, and the title-ending call
  from that thread faulted in the kernel. Only threads made from another hardware thread than 1 were exposed, and only
  when the stale state was read at the wrong moment: 86 exits went through before this one (hw08: 134, and its freeze
  at ~150 s amid the same sound-thread churn was surely this). **Fix:** the thread moves first thing in
  `ppu_host_thread_proc`, before its setjmp (patch 0006); `rh_thread_entry` no longer moves it. The SPU runs' setjmps
  (spu_channels.c, spu_drain.c) are on threads that never move.
- **The black screen:** draws now reach pipelines (hw08's fix held), and all 33 logged were `built-in vp 1, fp 1` and
  FAILED: the built-in programs aren't in the console's shader pack (shader_misses.txt has the built-in vertex
  program). `eng_guest_programs` falls back to them when the vertex program's size reads 0: rsx_vp_decompiler.c read
  the register file's words (host u32s, rsx_dispatch.c) through a little-endian byte read, so on the console every
  word was byte-swapped and D3's end bit never seen. **Fix:** the read is the host's own order; rsx_commands.c's state
  copy (stored as little-endian bytes for that read) now stores host order too (patch 0009). Identical on a PC.
  - **Checked:** work/vpbe/vp_endian_test.c decompiles 20,000 random programs (known opcodes, 1-24 instructions) as
    u32 words on x86-64 and on ppc64 under qemu: size, input analysis, branch bits and both HLSL forms identical, all
    20,000. The old read on ppc64 differs on all 20,000 (the control).
- **The log's lock:** the flusher found it busy on 1,022 of 1,167 tries, held mostly by the main thread:
  `[cellSpurs] chain ... END after N job(s)` was 1,320 of the 3,778 lines, one per chain walk, each a write to the USB.
  Now the first 16 walks and every 1000th, numbered (patch 0003).
- **The 8 s stop didn't come** (hw10 passed the sound engine's start; 3 runs of 6 stopped there). The watch stays.
- **Audio:** 24,356 frames played, 120 silent (the crackles); the music still decodes garbage (cellAtrac streaming).
- **Build:** build_console.sh now records applied xsdk patches (name + SHA-1) in the checkout's
  `.forever360-patches`: 0004 stopped reverse-applying alone once 0005 changed its context, and the build stopped.
- **Staged:** XEX 21:09 build (SHA-1 5583D78E…); EBOOT.elf, rehost.bin and disc unchanged. hw10's files removed from
  the USB after the copies were checked. linux64 builds. Not run on qemu or the PC this round (both changes are the
  identity on a little-endian host; the console-only move has no test host).

## 2026-11-20: ninth hardware run (hw09): froze about 8 s in again, at the sound engine's start; a watch added

The user's run of the 20:03 XEX: "it froze and the guide was not able to be opened pretty soon after launching".
Copied to work/hw09: f360.log (293 lines) and the one capture (flip 1's surface, black as always at flip 1).
- **The same stop as hw07:** the log ends between the 8 s beat and where the 9 s beat would be, less than a second
  after cellAudio's start: `cellAudio Init`, the console's render driver opened, the mixer placed on hardware thread
  4, the sound taskset and its two queues, `AttributeInitialize(nSpus=1)`. hw07 ended a few lines further on, at
  `bnusCoreDecoderServerThread`'s creation. hw05, hw06 and hw08 went through this point, so it is a race: two of the
  last five runs. No `[fault]` line, no vulkan4xenon refusal, 77 MB free. The lines after the 8 s beat's flush are in
  the file, so the drive's cache was still being written after them.
- **What the log can't tell:** whether the console stopped whole (a stack overflow does that, with or without a fault
  handler: xsdk HARDWARE.md, milestone 40's probe; so does a fault while r1 points at nothing) or the title stopped
  logging and swapping (the Guide draws through the title's swaps, so a renderer stuck behind a lock looks the same).
  Both early stops were at a host thread being made (the SPURS instance's two threads, a guest thread), hw08's late one
  right after a guest thread ended.
- **Looked at and ruled out by reading:** the guest stacks are committed at creation (vm_stack_allocate) and every
  thread the game made is 0x84000 or more; SRW locks and mutexes wait in the kernel (no spin); no chain walk runs near
  8 s (the second is at ~70 s); thread priorities from the guest are ignored on the console except xsdk's +1 for the
  audio feeder; xsdk's audio callback touches nothing of ours.
- **One risk removed:** the fault handler is the whole title's, and it ended the title for any exception at all, on
  any thread, logging first. Exceptions the kernel or XAM raise for themselves (a probe of a buffer, a thread name, a
  debug print) are theirs to take; logging there can re-enter the log's own write, and ending the title inside a
  kernel call can stop the console. Now it handles only fault codes raised in the title's code (the XEX image,
  0x82000000 up); anything else is counted (`exceptions passed on N (last code at address)` in the beat) and passed
  on, apart from demand commits of guest pages, which still happen wherever the access was.
- **The watch** (console/platform/f360_watch.c, xsdk patch 0005-log-watch, ps3recomp patch 0006 regenerated): every
  200 ms a watcher on hardware thread 5 at +4 writes a 1 KB record into a ring of 16 in `f360_watch.txt` beside the XEX
  and flushes it, without going through the log: the time, a pulse count per hardware thread at the default priority
  and at +4 (a default one that stops while the +4 one runs is a starved hardware thread), the log's line count and its
  lock's owner, the renderer's counts, the mixer's blocks and stage, the kernel's audio counts (played, silent), host
  threads being made (and which), guest threads started and ended, each guest thread's last call, exceptions passed
  on, demand commits. After the ring, the kernel thread objects it can name (main, roles, guest ids, CreateThread
  functions, pulses). A flusher puts the log on the drive every 100 ms for 3 minutes, never waiting for its lock. If the
  watch runs on after the log stops, the console was alive and the title stuck; if both stop together, the console
  stopped, and the last record says what was in flight. `F360_WATCH=0` turns it off.
- **Staged:** XEX 21:58 build (SHA-1 59CBD716…); EBOOT.elf, rehost.bin and disc unchanged. hw09's log and capture
  removed from the USB after the copies were checked. Copy `f360_watch.txt` with the log next time.

## 2026-11-20: eighth hardware run (hw08): the black screen found, every draw dropped; a frame a second in the level

The user's run of the 15:12 XEX: silent black until A was pressed, then minutes of black with "repeating tiny
distorted sound effects with pauses between them" (Guide still opened), then the audio stopped and the console froze.
Copied to work/hw08: f360.log (467 KB, 150 s) and 21 captures (flips 1-1302).
- **Every capture is black at every stage, the flipped surface included** (flips 150, 400, 800, 1300; the PC shows the
  autosave notice and the loading screen at such flips). So the game's own drawing produced nothing, not the present.
  And the log has none of the engine's `[rsx engine] pipeline ... -> ok|FAILED` lines, which it prints for its first
  32 pipelines whatever happens: no draw ever got as far as a pipeline.
- **Why:** `eng_guest_ptr` (rsx_draw_engine.c), through which every vertex, index and texture fetch goes, began
  `if (!vm_base) return NULL;`. The re-host identity-maps guest memory, so `vm_base` is NULL there by design and
  `ppu_vm_size` (0xFFFFFFFF) says the VM is up (vm.h `VM_READY`): every fetch failed and `sink_end` dropped every draw
  in silence. The SPU DMA guard had the same bug in hw01.
  - **Swept the runtime for the class** (`!vm_base` as "no guest memory", in files the console builds; work/
    fix_vm_base.py): the draw engine, `rsx_fetch_attrib` (rsx_vertex_fetch.c), the Vulkan backend's vtable texture and
    program paths, cellFs's guest-pointer helpers, cellMsgDialog's text, the GIF/JPEG/PNG decoders, SPU reservation-
    lost events (`spu_resv_lost_poll`: an SPU waiting on a lock line's change never woke), lifted jobs' and tasks'
    r3..r6 arguments (spu_lifted_job.h), lifted SPU threads, raw SPU images and lv2_register.c's SPU-thread and TTY
    syscalls (the game's own TTY lines, "[FS] file not found.", never showed on the re-host). Diagnostics left alone.
  - **And the little-endian-only code the console had never reached** (draws never ran): `rsx_rd_bef` loaded a word
    and swapped it (every float attribute scrambled on a big-endian host), `rsx_process_vp_run` byte-swapped vertex
    program words and constants with `__builtin_bswap32`, `eng_row_convert`'s ARGB<->RGBA rotations assumed the load
    order, and `swap_components` swapped 16/32-bit texel components that a big-endian host (and vulkan4xenon, which
    takes each component in the CPU's byte order) already has right. Each now reads bytes in order or switches on
    `__BYTE_ORDER__`. The fetch plan (rsx_vertex_compact.c), decode_texel and the fragment program reader were already
    byte-wise.
  - ps3recomp patches 0005 and 0007 regenerated, new 0009-big-endian-identity-vm-host (12 files).
- **The level at a frame a second:** from 76 s the main thread (t1) sat in `RunJobChain` (from 0x3D7190), ~60 chain
  walks and ~180 SPU jobs a second, flips ~1 a second. With `SPURS_JC_SYNC` every job runs on the main thread (before,
  the per-run walker threads ran on the same hardware thread anyway). Which jobs cost what is unknown, so the console
  now logs `SPU_JOBPROF=10` (f360_defaults.h): each job image's count and time every 10 s. Next: run a JOBLIST's jobs
  on the SPU hardware threads (3-5) in parallel and wait, and cut the per-job 256 KB calloc and LS copy-back.
- **Memory:** free fell from 283 MB (1 s) to 53 MB (16 s, the game's 186 MB heap touched) and 36 MB from 91 s.
  Draws will now allocate textures in vulkan4xenon's memory on top; watch `free` in the beat lines.
- **The freeze:** the log ends ~150-160 s (beats every 10 s past 120 s, flushed with them) amid sound-thread churn
  and chain walks; no fault line. Not explained yet.
- **Checks:** PC hw08pc1 (110 s, Xenos mode): no crash, into the level (12,971 walks); the PC's behaviour is unchanged
  by construction (vm_base is set there; the byte-order fixes keep the little-endian path). qemu hw08q: the game's TTY
  lines now show ("[FS] file not found."), the usual pace. Draws can't be checked off the console: qemu has no
  renderer.
- **Staged:** XEX 20:03 build (SHA-1 710FC3D5…); hw08's log and 21 captures removed from the USB after the copies were
  checked.

## 2026-11-20: seventh hardware run (hw07): froze about 8 s in; the log can't say where

The user's run of the 12:08 XEX: "Froze again". Copied to work/hw07: f360.log (296 lines) and the one capture,
f360_cap_00001_surface.bmp.
- **What the log shows:** the same start as hw06 up to the sound engine's start. The first chain walk ran
  synchronously on the main thread at 2 s and ended normally (image 9, one job). Flip 1 at 5 s was captured: the
  surface is all black, as the PC's flips 1-42 also are (hw07pc1), so it says nothing about the black screen yet. The
  last lines are cellAudio's start, the atrac3plus SPURS instance and `bnusCoreDecoderServerThread`'s creation, under
  the 8 s heartbeat. No `[fault]`, no vulkan4xenon refusal.
- **Why the end may not be the freeze:** xsdk's log writes each line synchronously, but through the console's FAT
  driver into a 1 MB file reserved at start and never closed. A whole-console freeze keeps what had reached the
  drive, so the last seconds of lines can be missing, the heartbeat's included. hw06 went through this same point
  into the music, and none of this round's changes run between 6 and 9 s: the capture had finished at 6 s, and the
  second chain run comes at the item load (~50 s on qemu). The cause is open.
- **For the rerun (same code as the freeze):**
  - xsdk patch 0004 adds `xsdk_log_flush()` (`NtFlushBuffersFile` on the log's file); the heartbeat calls it after
    each beat, so the file on the USB is at most a second behind.
  - The heartbeat's first line adds the title's free memory (`MmQueryStatistics`, `free N MB`), as running out of
    memory is one way the whole console stops.
  - If it freezes again: xsdk can also send every line over UDP as it's written (`net_log.txt` beside the XEX naming
    the PC as "<address> <port>"), which loses nothing; it needs the console on the LAN and a listener on the PC.
- **Staged:** XEX 15:12 (SHA-1 6C4EC8F0…); EBOOT.elf, rehost.bin and disc unchanged. hw07's log and capture removed
  from the USB after the copies were checked.

## 2026-11-20: sixth hardware run (hw06): sound and both movies, then a fault loading the prince; still black

The user's run of the 21:01 XEX: "still a black screen but there was audio this time", clipped at first; after a few
presses of A, the opening cutscene's audio, then back to the dashboard. Log copied to work/hw06/f360.log; the save the
game made is on the USB (gamedata/.../BLUS30336_KD00).
- **hw05's fixes held:** flips from 5 s and at 30 a second from 25 s (1485 by 76 s), the sound engine's commands and
  replies, the music (BGM.nub), the save created, `OPENING.pam` (closed at once by the presses) and `OsEn/MAIN_01.pam`
  played through cellSail.
- **The fault (76 s):** `read of 00000014` at 0x94578 in 0x93C08 on the first `GDV::RequestPool` thread (stack
  0x1D801000), called from 0xAB948 while the prince's items were built after MAIN_01 (0x78D88 → 0xBD860 → 0xBCFE0 →
  0xB5020 → 0xAB948 → 0x93C08).
  - **Reproduced on qemu** with a flip-timed pad script (`PAD_CLOCK=flips`, LEFT/CROSS/START every 40 flips from 300):
    same object, 0x17AD3E90, a minute in. gdb-multiarch (installed in the distro) on qemu's gdb stub
    (`qemu-ppc64 -g 1234`, breakpoints at guest + delta 0x3BFF0000; work/q7.sh, work/gdb1-4.cmd) did the rest.
  - **What happens:** 0xAB948 takes the item's model from the item table (`table[id].+8`, id 5198) and reads entries 4
    and 5 of its XMD header through 0x3D62A8; when neither exists it leaves obj+1248 null and 0x93C08 reads
    `[obj+1248]+20`. The buffer was all zeros. 0xA0F30 registers the item package (`XMD\1`, 0x15855190) and copies
    each entry into its own buffer through 0x1B5A98, which doesn't copy on the PPU: it queues a SPURS job (binary
    0x563200, a 256-byte descriptor with dest, src and size) in a JOBLIST on the game's one chain (0x11B12600) and
    runs the chain (0x3C3768 → `cellSpursRunJobChain`). Nothing waits for it. On the PS3 the SPUs finish a 29 KB copy in
    microseconds, long before the request thread builds the objects; ps3recomp walks each run on a thread created for
    it, so the objects were built first.
  - **The PC loses the same race:** a probe in the lifted 0xAB948 (hw06pc2) saw 238 of its first 400 calls read a
    zeroed buffer, obj 0x17AD3E90 first. It survived because the PC's guest memory reads address 0x14 as zero; the
    console's and qemu's don't map it.
  - **Fix (patch 0003, cellSpurs.c `jc_walk_here`; on in every build through f360_defaults.h `SPURS_JC_SYNC=1`):** a
    run walks the chain on the calling thread before `cellSpursRunJobChain` returns. A run that arrives while another
    thread walks waits for that walk and then walks itself, as the walker's pending lap did. The atomic `running`
    flag is the only lock (no mutex, so no xsdk zero-init trap). Katamari uses no job guards (which can block a walk
    for 20 s) and no Join or Kick. On the console the per-run walker threads ran on their creator's hardware thread
    anyway, so the main thread loses no parallelism and stops creating two threads a frame.
  - **Checks:** PC hw06pc3: all 400 probed calls find their XMD header (0 zeroed), and the loading screen draws the
    prince (work/run/hw06pc3/cap2402p.png). qemu hw06f (under gdb): obj 0x17AD3E90 finds its data, 1714 probed calls
    all found theirs, and the run went 120 s and ~800 flips past the old fault.
- **The next fault, found by hw06f at 290 s:** `spu_run_spurs_job` (spurs_job.c) reads the job descriptor's +0x4C as a
  pointer and the word it points to as a "command" (`g_spurs_job_cmd`, for another title's SGX audio bus queries).
  Katamari's job 0x55E480 (image 7, first run in the level) keeps data there; the PC read zeros through it, qemu
  faulted. **Fix (patch 0006):** the word is read only for its one consumer, `jc_signal_done`'s completion event:
  not at all with `SPURS_NO_CHAIN_EVENTS` (Katamari's setting, where no such event is sent), only with a mailbox
  reply, and only through a pointer in committed guest memory (`mfc_ea_range_committed`).
- **Still black:** the game presents (1484 presents by 76 s), vulkan4xenon refused nothing ("not supported" would be
  logged), and no shader was missing from the pack. Which step loses the picture can't be told from the log, so:
  - **Frame capture (patch 0007, rsx_vulkan_backend.c `vk_cap_*`):** `F360_CAPTURE=<flip>,...` (on the console:
    1,6,40,150,400,800,1300,2000, from f360_defaults.h). From each listed flip, three presents each read one stage back
    and write it beside the XEX as `f360_cap_<flip>_<stage>.bmp` (640x360) with a `capture:` line in the log (lit %,
    mean colour, centre pixel): the flipped surface as the engine drew it, the target after the flip's blit (what the
    present samples), and the present's own pass drawn into an image of the swapchain's format. The first stage that
    is black names the step. The buffers (~7.4 MB) go after the last point.
  - Also logged: the first four flips' surfaces (handle, size, format) and any flip of a surface that is no colour
    target.
  - Checked on PC (Xenos mode, guest programs, `F360_VK_PRESENT_TEST`): the stages match each other, upright, e.g.
    the autosave notice at flip 902 and the loading screen at 2402.
- **Then the level load crawled:** with every run a walk from the chain's entry, the loader's hundreds of copy flushes
  each re-ran every copy before them (qemu hw06g/h: 0.5 flips a second for minutes in the load; PC hw06pc3: 95,000
  jobs in 110 s against vk1's 53,795 in 90 s). A trace (`SPURS_JC_TRACE=<walks>`, stderr; hw06pct/hw06pc5) shows how
  the game feeds its chain: each flush overwrites the END with a NOP and puts NEXT/JOBLIST/END after it, the chain
  crosses to its second buffer (0x11AF0390) by a NEXT, and now and then the game rebuilds it from the entry.
  - **Fix (patch 0003, `jc_resume_pc`):** on the PS3 an append that lands while the SPU is still working is picked up
    where it is, and one after the END restarts the chain from its entry. A synchronous walk always found the chain
    stopped. It now takes the first order when that is safe: if the commands from the entry up to where the last
    walk ended hash the same as when it ended (each word, a JOB's descriptor, a JOBLIST's header and descriptors) and
    the END there has been overwritten, it carries on from there. A rebuilt chain, nothing appended, or
    CALL/RET/GUARD/ABORT on the way walks from the entry as before. Synchronous walks only; upstream's walker thread
    is unchanged.
  - **Checks:** PC hw06pc5 (110 s): 256 of the first 300 walks carried on, the others restarted where the chain was
    rebuilt; 10,244 jobs in all (largest walk 13 jobs, against 160–196 before); the loading screen at flip 2402 as in
    hw06pc3; no crash. qemu hw06i: the load at full speed (74 flips in 10 s where hw06h made 5), past 300 s and 2759
    flips (hw06f's fault was at 290 s, ~2086 flips) with no fault; qemu hw06j (`SPU_JOBPROF=20`): image 7 ran 421
    times in its first 20 s of use, no fault.
  - Each job still callocs a 256 KB local store (spurs_job.c), a cost for later.
- **Staged:** XEX 12:08 (SHA-1 D874774E…; it replaced the 11:50 one, 454E41C6…, before any console run); EBOOT.elf,
  rehost.bin and disc unchanged (the disc's TOC, DAT and EBOOT.BIN checked against the originals this round). hw06's
  f360.log removed from the USB after the copy was checked. The next run writes up to 24 `f360_cap_*.bmp` (~16 MB)
  beside the XEX. Patches 0003, 0006 and 0007 regenerated; all eight reverse-apply. The probe in the lifted 0xAB948 was
  temporary (work/lift restored, PC rebuilt).

## 2026-11-19: fifth hardware run (hw05): black screen, the main thread waiting on vblanks that never came

The user's run of the 14:34 XEX: "stuck on a black screen". Log copied to work/hw05/f360.log. No fault; the log ran
104 s.
- **Further than ever:** shader pack (27 programs) and bundle (37 containers) loaded, no run-time xost; the drawn
  present was set up (`present: drawn into the swapchain`); the renderer was up in 1151 ms; the game flipped 7 times;
  cellAudio, the mixer threads and the render thread started; the TOC/DAT loader read up to the first zlib block.
- **Then nothing moved:** from 13 s the main thread made ~1000 `sys_timer_usleep` a second and no imports, the
  loader threads sat in semaphore waits and the render thread too, for 90 s.
- **Why:** the main thread was in the game's vsync wait, 0x36B690: `while (obj[+352] < n) sys_timer_usleep(300)`
  through a raw `sc`. Only the game's vblank handler (0x36AA38, `SetVBlankHandler(0x5BA2E8)`) increments obj+352.
  ps3recomp delivers vblank/flip/user handlers in `ppu_gcm_pump`, on whichever guest thread next makes an import
  (ppu_hle.cpp) or, in the lifted build, a timer sleep (ppu_loader.cpp `lv2_syscall`, num 141/142). The rehost's
  `lv2_syscall` (rehost_glue.c), "what ppu_loader.cpp's lv2_syscall does without its diagnostics", had left that
  pump out. And ppu_hle.cpp's fast path (uncontended lwmutex lock/unlock) returns before its pump. Once the loader
  went quiet, the only thread making imports was the sound mixer (`_cellsurMixerMain`, ~1100 a second), all
  lwmutex fast paths, so no handler was delivered again. qemu got through only because its slow loader kept
  making slow-path imports while the main thread waited.
  - **Fix:** the rehost's `lv2_syscall` pumps at 141/142 as the lifted build does.
- **Also found: the console never got forever360's runtime switches.** `SPURS_QUEUE_PUSH=1` and
  `SPURS_NO_CHAIN_EVENTS=1` were set only by tools/run_pc.ps1, so on qemu and the console the push was upstream's
  no-op. bnusCoreUpdateThread (t7) pushed its first `STAT`, nothing arrived, and it sat in the blocking pop for
  `END ` from then on (`t7 nid 91066667 x4 sc 130 x1` in every beat; on PC it loops every ~5 ms).
  - **Fix:** console/rehost/f360_defaults.h, applied at the top of main in all three builds (pc/main.cpp,
    rehost_main.c for qemu and the console); the PC runner no longer sets them. rehost_main logs both values.
- **The game does use r13** (the phase-1 census said it didn't): 26 `addis rX,r13,0` in .text, all in its C
  library (0x43B020–0x464538: `_Mbtowc`'s shift state at 0x44F200, errno and the like). On the PS3, r13 is the PPU
  thread's TLS pointer (block + 0x7000). Re-hosted code ran with the host's: glibc's thread pointer under qemu, the
  processor control region on the console. Found while checking this round's build on qemu:
  - `sprintf("%d")` there gave `%d`. The game's `_Printf` (0x442A18) only takes a character as a conversion when
    `_Mbtowc` decodes it as 37, so the shader loader opened `shvar_%d_VS.vpo`: the "shvar_%d divergence" open since
    2026-11-18, which is this.
  - hw05a and hw05b (qemu, 200 s) died silently right after the first save, with and without the env defaults, the
    point where the shader loader starts formatting. hw03c had survived it by luck of what sat in host TLS.
  - On the console those writes went 0x7000 below the processor control region, which xSDK and the kernel use.
  - **Fix (rehost.c, `rh_patch_r13`):** each site branches to a trampoline that reads the thread's TLS pointer from a
    table indexed by r1 >> 16 (`rlwinm rX,r1,18,14,29; addis/lwz rX,T`), touching rX alone as the addis did. The
    table starts all the main thread's (from `sys_initialize_tls`); each created thread gets its own block (image
    copy, from 0x0E080000) and its stack's 64 KB blocks (lv2's stack information), as ppu_loader.cpp's thread entry
    gives lifted threads.
- **Threads come and go, and their stacks never came back.** Past the save, hw05c created 235 threads in 200 s (113
  `CnuSound2Thread`, 112 `bnusCoreDecoderAT3PThread`: one per streamed sound). The per-thread TLS blocks ran out
  (my first cut bumped), and so would the guest stacks: `vm_stack_allocate` only bumps, ~1 MB a thread, and the
  console's stack region is 32 MB of committed memory (0x1D800000). The console would have refused threads
  (ENOMEM) seconds into the sound.
  - **Fix:** sys_ppu_thread_create reuses a finished thread's stack (patch 0006): a FREE slot keeps its last stack
    until reused; take this slot's if it fits, else the best fit from another FREE slot (which takes this one's),
    else allocate. TLS blocks are one per thread slot (0x0E080000 + id × 4 KB), re-made from the image at each
    start. rh_thread_entry logs each stack higher than any before ("(new)").
- **Checks:**
  - qemu hw05c (all of the above but the reuse, 200 s, the usual pad script): 26 r13 sites rewritten, main r13
    0x0E007000, created threads with their own blocks. The sound engine's STAT/`END ` round trips run (as on PC).
    Past the save for the first time as the PC goes: no failed opens (448 `shvar_%d` before), then cellSail's
    `Movie/OPENING.pam` and the ATRAC music (streaming not implemented, as on PC: a later gap).
  - qemu hw05d (everything, 240 s): 850 thread starts, 15 stacks ever allocated (the highest ends 0xD0D55000), no
    failed opens, the time limit reached with the usual exit.
  - PC hw05pc (40 s): the queue push is on with run_pc.ps1 no longer setting it. PC rebuilt with the stack reuse.
  - Console binary: `lv2_syscall` pumps at 141/142 (cmpldi), `s_tp_table` in .bss at 0x827D3140 (32-bit mode wraps
    the trampolines' sign-extended addis), the bundle reference still linked.
- **Better beat lines:** a thread polling through a raw `sc` showed only `ppu_context.lr`, the last import's return
  address (0x349BA4, a mutex unlock), not the loop. Each syscall trampoline now stores its site in its own frame
  (+144; 22 words a trampoline), and the trail keeps the site, the guest LR there and each import's caller. The
  per-thread part of the beat moved to its own lines (`t1 nid X<-caller xN sc 141@site<-lr xN`), five threads a
  line, as xsdk_log_write takes 512 bytes.
- **Staged:** XEX 21:01 (SHA-1 F4090D3C…); EBOOT.elf, rehost.bin and disc unchanged. hw05's f360.log removed from
  the USB after the copy was checked. ps3recomp patch 0006 regenerated (stack reuse); all eight reverse-apply.

## 2026-11-19: fourth hardware run (hw04): 10 s in, a fault in an uninitialised mutex; textures and shaders fixed

The user's run of the 09:37 XEX: "crashed again". Log copied to work/hw04/f360.log. The scratch block and save data
at 0x0F900000 held; no demand commit fired.
- **The game ran about 10 s:** cellGcmInit, the display buffers, the first flip, the TOC/DAT loader threads, NP,
  pads, fonts, cellAudio with the render driver, the atrac3plus SPURS instance and the mixer threads.
- **The fault:** `C0000005 at 800890F8 ... read of 00000014` on hardware thread 4, LR in `pthread_mutex_unlock`
  (xsdk src/pthread.c): `RtlLeaveCriticalSection(NULL)`, right after cellAudio opened its second port.
  - xsdk's `PTHREAD_MUTEX_INITIALIZER` (and COND, RWLOCK) is 0xFFFFFFFF, made into an object on first use; glibc's is
    zero. A zero-filled mutex (a static, or in a calloc'd struct, as ps3recomp's runtime has 37 of in structs)
    locked as `ENOMEM` (no exclusion at all) and then faulted on unlock. Works on qemu and the PC, never here.
  - **Fix, for the class:** tools/xsdk/patches/0003-zero-filled-pthread-objects.patch: zero counts as not yet made
    for mutexes, condition variables and rwlocks (lock, unlock, destroy). build_console.sh now applies
    tools/xsdk/patches and rebuilds libxsdk.a itself, as build_probe_a.sh did.
- **The drawn present was refused:** `vulkan4xenon: not supported: more than 16 samplers a stage`, pipeline -8, so
  the window was dropped again.
  - vulkan4xenon's bindings run 0–31, and a combined sampler's fetch slot, which xost makes its binding, must be
    below 16 (src/pipeline.c, `V4X_MAX_SAMPLERS`). Xenos mode put unit n at binding 16 + n. **Every textured game
    shader in the bundle had slots 16–19,** so every textured draw would have been refused the same way.
  - **Fix:** Xenos mode's bindings (rsx_shader_spirv.h): register(sN) is binding N, the two blocks at 16 and 17
    (`EResUbo` shifted 16). The backend names bindings through `VK_B_*`, the same values as before outside Xenos mode.
    Bundle now: sampler slots 0–3, blocks 16 and 17.
- **Depth-only clears failed the command buffer:** `depth image clears of depth or stencil alone`, then
  `vkEndCommandBuffer failed (-8)`. vulkan4xenon clears an image's depth and stencil together only (one register).
  The game clears depth alone (`mask=0x1`) and both (`0x3`), so the stencil must survive the former.
  - **Fix:** in Xenos mode a clear of one aspect waits on the depth object (`zc_aspect`), and the next engine pass
    with that depth attachment clears it with `vkCmdClearAttachments` over the render area. A later clear of the
    other aspect makes it a whole clear, done on the image at once.
- **The shader bundle was never linked:** `v4x_shader_bundle` is a weak reference in vulkan4xenon and f360_bundle.c
  sat in the f360_rt archive, so the linker left it out; the console compiled each module with xost at run time
  ("vulkan4xenon: compiled SPIR-V ..."). shader_pack_xsdk.c now refers to it (`f360_shader_bundle_ref`) and logs the
  pack's and bundle's sizes. The XEX grew 0.19 MB, the 37 containers.
- **The fault handler's back chain** read xsdk frames at +4 and printed nothing; it now takes the word at 0 (xsdk's
  32-bit frames) and falls back to +4 (the guest's doubleword links).
- **PC check (pdtest3, vkx4's pad script, 90 s):** frames 300–1200 match vkx4 byte for byte (1200 is full screen),
  the title screen matches by eye, and later frames drift with timing as in every run. Xenos mode's new bindings and
  the held depth clears ran there too. New cache work/shaders/xspirv4 (27 programs, xost takes 27 of 27); pack and
  bundle rebuilt from it alone (the older caches have the old bindings). The hw03 set is kept in
  work/shaders/console_hw03.
- No qemu run: none of this round's changes are in the linux64 build (xsdk, the Vulkan backend, the shader pack).
- **Staged:** XEX 14:34 (SHA-1 4B408282…). hw04's f360.log removed from the USB after the copy was checked.
- ps3recomp patch 0007 regenerated; all eight reverse-apply, 38 of 38 files.

## 2026-11-19: third hardware run (hw03): the renderer is up; a fault at cellGcmInit, caught

The user's run of the 19:46 XEX "crashed to dashboard pretty quickly": the fault handler's doing. Log copied to
work/hw03/f360.log.
- **The renderer's set-up finished** in 1050 ms on hardware thread 2. Every step logged, and the first FIFO drain and
  first keep-alive present returned. The threads went where they were placed (heartbeat 5, renderer 2, SPU 3).
- **But it had dropped to headless:** `swapchain images cannot be blit destinations`. vulkan4xenon's swapchain images
  are colour attachments alone (`imageUsage` must be exactly `COLOR_ATTACHMENT`, vulkan4xenon:src/swapchain.c), and
  its drawn blit takes no swapchain image as a destination (`drawn_level` wants a texture), so the backend's
  present-by-blit can't work there. Even without the fault, nothing would have reached the screen.
- **The game then ran to `cellGcmInit`** (sysmodules, SPURS, the first job chain, a task, the first save's set-up)
  and faulted: `code C0000005 at 821824C8 ... write to 0F800000`, in `vm_write32` called from `gcm_guest_write32`
  (ppu_sysprx.cpp). `gcm_guest_alloc` bumps from a fixed 0x0F800000, which the console's map never reserved. The
  handler logged it and ended the title, as intended.
- **The same class elsewhere:** ps3recomp keeps fixed guest scratch outside any allocator.
  - Save data's callback structs at 0x024E0000 (cellSaveData.c), which the game reaches at the first save: on the
    console that is inside xsdk's own heap (0x00810000 + 48 MB). It would not fault; it would overwrite the host heap.
  - Game data's at 0x02520000 (cellGame.c), the same.
  - SPU segment tables and staged images at 0x0D000000–0x0E000000 (lv2_register.c, ppu_sysprx.cpp), never
    reserved.
  - The rest (0x02000000, 0x03200000, 0x0F000000) are behind title-specific environment switches or are camera code.
- **Fixes:**
  - A 3 MB scratch block at 0x0F800000 (`RH_SCRATCH_BASE`, rehost.h), reserved and committed: the GCM context bump,
    save data at 0x0F900000 (`cellSaveData_set_scratch_region` before the game runs), game data at 0x0F920000
    (cellGame.c under F360_XSDK). 0x0D000000 +16 MB reserved for the SPU tables.
  - **Demand commit in the fault handler:** an access violation on a guest address (0x004B0000–0x2FFF0000, not
    xsdk's heap) that nobody reserved, or reserved and never committed, commits that 64 KB and returns -1 (continue),
    so the instruction runs again (the probe resumed 13 faults this way). Each is logged, `[fault] committed ...
    on demand`, up to 48, so the next run lists any fixed address still missing.
  - **A drawn present** (rsx_vulkan_backend.c, `vk_pd_*`), in Xenos mode: a render pass on the swapchain image draws
    the target over the fitted rectangle with two small Xenos-mode HLSL shaders, the rest cleared black, and leaves
    the image in `PRESENT_SRC`. The swapchain asks for `COLOR_ATTACHMENT` alone there, and the target is made sampled.
- **Checked on the PC:** `F360_VK_PRESENT_TEST=1` draws each present the same way into an image of the target's size
  and the dumps read that back. With vkx4's pad script (pdtest2), frame 1200, a full-screen frame, matches vkx4's
  byte for byte; earlier frames match too, and later ones drift with the game's timing as runs do.
- **Shaders:** the PC run put the two present shaders in work/shaders/xspirv3. xost takes 27 of 27
  (`check_shaders.py`). Pack and bundle rebuilt from xspirv2 + xspirv3: 27 entries (the old set kept in
  work/shaders/console_hw02).
- **qemu (hw03a–c):** at 140 s the run twice ended right after the first save; the PC was busier and the save
  slower, so the time limit came first (the exit code is 139 at every exit, hw02a's too). At 200 s (hw03c) it runs
  past the save as hw02a did: the presses at 140 and 160 s, the exit's memory report, and shvar_%d still opened 448
  times. None of this round's changes are compiled into that build (console-only blocks; no Vulkan backend there).
- **Staged:** XEX 09:37 (SHA-1 8E7ACEDC…). EBOOT.elf, rehost.bin and disc are unchanged. hw03's f360.log was
  removed from the USB after the copy was checked.
- ps3recomp patches regenerated: 0006 adds cellGame.c (20 files), 0007 has the drawn present. All eight
  reverse-apply, covering 38 of 38 files.

## 2026-11-18: second hardware run (hw02): the same stop; the renderer's set-up never finished

The user's run of the 16:56 XEX: a black screen again, and Xbox Home froze. Log copied to work/hw02/f360.log.
- **It stops where hw01 did,** after `GetLabelAddress(0x83)`, with the new map's ranges and spans all granted. So the
  map was one fault but not the stop.
- **The renderer's set-up never finished, in either run.**
  - The last renderer lines are xsdk's display lines from vkCreateDevice's boot logo (`display: the line counter
    reached ...`).
  - The backend's own next line, `guest programs: on`, never came; neither did the init-time line.
  - So the frame clock never drained the FIFO and never presented. The game waits on the GPU after its first
    clears, and Xbox Home waits for a swap.
- **Then the console stopped.** SPU task 0 logged `sleeping 1s in WAIT_SIGNAL` and never `2s`; on qemu it logs
  every second. stdout's `SetTile`/`SetVBlankHandler` lines were lost in the buffer, because the flush thread stopped
  too.
- **Every thread ran on hardware thread 0.** xsdk starts a thread on its creator's hardware thread (GUIDE.md,
  Threads), and nothing here placed one. The guest's main thread, the renderer, the SPU workers and the flush thread
  all shared it. On the console build the runtime's SetThreadPriority is a no-op.
- **The exit needs no title code.** Xbox Home ends a title that keeps swapping, with no exit call (GUIDE.md: "Xbox
  Home ... ends the title without `exit`"). `xsdk_on_terminate` is only for saving state then. The freeze is the
  missing swap, or a stopped hardware thread.
- **The cause is not known yet.** It is one of: a fault (xsdk has no handler, so it freezes), a stack overflow
  (uncatchable), or a stall in vulkan4xenon's set-up. The next build is made to tell these apart, and to fix the
  thread layout in any case.
- **Changes in the next build:**
  - **Hardware threads** (`f360_thread_place`, platform/rehost_xsdk.c):

    | Hardware thread | Runs |
    |---|---|
    | 0 | the game's main thread |
    | 1 | its other PPU threads |
    | 2 | the renderer (FIFO drain, Vulkan) |
    | 3–5 | SPU job threads, in turn |
    | 4 | cellAudio's mixer |
    | 5 | the heartbeat |

  - **The renderer starts first.** The boot waits up to 20 s for it before entering the game. Its stack is 2 MB
    (was 1 MB), painted at the start so its depth can be reported.
  - **Set-up steps are logged as they start.** `VK_PHASE` in rsx_vulkan_backend.c, and each first FIFO drain and
    present with its end, go straight to the log through xsdk_log_write.
  - **A heartbeat on hardware thread 5,** each second for 2 min, then every 10 s. It logs the renderer's step, its
    flips, presents and drains, its stack depth, and each guest thread's last HLE NID and syscall with counts
    (`g_rh_trail`, rehost_glue.c).
  - **A fault handler** through RtlSetVectoredExceptionHandler (xboxkrnl 0x36D; HARDWARE.md, milestone 40's probe).
    It logs the code, IAR and LR (with guest addresses), the registers and the back chain. Then it ends the title
    with XamLoaderTerminateTitle, which went to the dashboard in 2 s in the probe.
  - **stdout and stderr are unbuffered** on the console.
  - **The verbose wait lines are off** on the console. With stderr a file, `ps3_log_verbose` defaulted to on:
    ~470 lines a second on qemu.
- **qemu after the changes (hw02a, 140 s, same pad script):** 2875 flips, the save at 120 s, 0 skips, and
  shvar_%d still opened 448 times. The shared changes changed nothing there.
- **Staged:** XEX 19:46 (SHA-1 AA151377…). EBOOT.elf, rehost.bin and disc are unchanged. hw01's f360.log was
  removed from the USB after the copy, so the next log holds this run alone.
- ps3recomp patches regenerated: 0006 adds ps3_log.h and ps3_stdio.c, and 0007 has the set-up steps. All eight
  reverse-apply, covering 37 of 37 files.

## 2026-11-18: first hardware run (hw01): black screen; guest memory past the title's address space

The user's run of the 11:39 XEX: a black screen; the Guide opened, and leaving through Xbox Home froze the console.
Log copied to work/hw01/f360.log; it stops at `GetLabelAddress(0x83)`, before the game's first frame.
- **Cause: the console memory map reached past 0x2FFF0000,** the end of the title's 4 KB-page space (probe A's free
  region, 0x00070000 +0x2FF80000).
  - RSX local memory at 0x25000000 +256 MB and the SPU windows at 0x36000000 were refused (0xC000000D), and the
    commit of RSX's first span then failed (0xC0000018).
  - The game's first write to local memory faulted, and the console stopped there (no fault handler).
  - New map (vm.h `F360_XSDK`, platform/rehost_xsdk.c):

    | Range | Holds |
    |---|---|
    | 0x04000000 +64 MB | HLE heap, audio ports, sys_vm (above xsdk's 48 MB heap at 0x00810000) |
    | 0x08000000 +2 MB | SPU windows |
    | 0x1F800000 +8 MB | HLE inject window (its users stay in 1 MB) |
    | 0x20000000 +0x0F900000 | RSX local memory: all 249 MB of the localSize cellGcmSys reports, ending at 0x2F900000 |

  - The TLS block, main stack, user memory and guest stacks are where they were.
- **Xbox Home froze because the title stopped swapping.** XAM draws the Guide through the title's swaps, and leaving
  through Xbox Home waits on a fence only a swap writes (xsdk docs/HARDWARE.md, "The Guide, milestone 37").
  - The frame clock presented only on the game's flips. It now shows the last frame again
    (`rsx_vulkan_backend_present_again`) whenever the game hasn't flipped for 50 ms, black before the first frame.
  - It logs the backend's init time once.
- **SPU job threads asked for 256 MB stacks.** ExCreateThread refused them (0xC000009A), and they fell back to the
  1 MB default. The test host now measures the depth at the end of a run (`spu_async_report_stacks`): 336 and
  337 KB after 200 s (work/run/hw01r). The console asks for 2 MB (`F360_SPU_JOB_STACK`).
- **The SPU DMA guard refused every guarded transfer on the re-hosted builds.** `mfc_ea_range_committed` returned 0
  while `vm_base` was NULL, and the re-host's identity map always has it NULL.
  - Every GETLLAR/PUTLLC of job image 9, which sets the frame loop's event flags, was skipped on qemu and the
    console (`[spu-atomic] ... uncommitted -- skipped`), and so were some DMA gets.
  - It now tests `ppu_vm_size` too.
  - The console's VirtualQuery asks the kernel (NtQueryVirtualMemory) instead of answering "committed" for every
    address. VirtualAlloc's commit there goes through `rh_commit`. So a transfer into a reserved, uncommitted page
    commits it first, and one to a free address is refused.
- **The big-endian divergence is still open.** With mvq1's pad script (hw01s, 260 s) the run has 0 skips (was 18),
  saves at 120 s, and then opens `Express/Shader/shvar_%d` 448 times as before. (hw01r, without input, never got
  past the title screen.) The skips weren't its cause.
  - The test host's `lvlx` trampolines (platform/rehost_linux64.c) saved their two vector temporaries at r1-288 and
    r1-272, inside the 288 bytes under r1 that the PS3 ABI gives leaf functions without a frame, where they keep
    r14-r17. The frame is now 448 bytes, so every save lies below that area. hw01t (260 s, same script) still
    opens shvar_%d 448 times, so that wasn't the cause either.
  - The console's thunks are clear of it: the sc trampoline makes a 512-byte frame first, and HLE stubs are
    reached by a call.
  - Still open. The console runs `lvlx` natively and the record forms in 32-bit mode; its log after the first save
    (`Express/Shader` opens or not) says whether this is qemu's.
- XEX staged 16:56 (SHA-1 B6087F77…): the new map, keep-alive presents, 2 MB SPU job stacks and the DMA guard fix.
  EBOOT.elf and rehost.bin unchanged.
- The test host's end-of-run memory report still ends the process at its 0xC0000000 scan (exit 139); the stack
  lines print before it.
- ps3recomp patches regenerated: 0006 adds spu_dma.h and spu_workload.c, and 0007 has the present path.

## 2026-11-18: movies converted and played through cellSail; xSDK lessons from the other ports applied

Staged in `E:\Apps\forever360`: f360.xex (SHA-1 B43ECBC8…, 11:14) and the converted movies.
- **Movies (game data, work/movies):**
  - The disc's 16 PAMF movies are MPEG-2 1920x1088 at 32 Mbit/s with ATRAC3plus 5.1 (48 kHz, 1,712-byte
    frames). Neither decodes in real time on Xenon.
  - `tools/convert_movies.py` makes each one a `<name>.mpg` (MPEG-1 960x544 at 4 Mbit/s, MP2 stereo 224 kbit/s)
    beside a header-only `<name>.pam` (the first 2 KB, which cellPamf reads): 3,305 MB to 402 MB.
  - `tools/pam_audio.py` unwraps the ATRAC3plus access units from private stream 0xBD into OMA, which FFmpeg
    decodes; FFmpeg's MPEG-PS demuxer doesn't take PAMF's audio.
- **cellSail (patch 0008), rewritten.** The game drives the SDK's asynchronous player:
  - Each call (Boot, OpenStream, Start, Stop, CloseStream) completes with PLAYER_CALL_COMPLETED. The game's
    handler (0x3F1F50) turns that into `cellSailFutureSet`, and the game waits in `cellSailFutureGet`; the stub's
    futures did nothing, so it called PlayerStart over and over.
  - States are the SDK's (INITIALIZED 0 … RUNNING 6 … CLOSE_TRANSITION 8); ps3recomp's enum and error codes were
    wrong. `DescriptorGetStreamType` returns the type in r3 (the stub wrote through a garbage pointer).
  - The database is a CellPamfReader over the header. The game counts streams with group types 0x14/0x15
    (any video/audio), and cellPamf now reads the retail layout (count at 0x6D, table at 0x88, 0x30 a stream,
    MPEG type codes); ps3recomp's own layout found 0 streams.
  - The game sizes its two ARGB (0xA5) movie textures from formatChanged before Start (it copies the format to
    +0x4C4 of its movie object). So formatChanged is sent at OpenStream and on SetPreferredFormat (it asks for
    ARGB at 0x0, "as the stream is").
  - Then its alloc callback gives three frame buffers in VRAM, GetFrame fills the next one from pl_mpeg (frames
    decoded against the time since Start, late ones dropped), and SoundAdapterGetFrame gives float PCM.
  - Video and audio use separate pl_mpeg decoders, so an audio pull never waits for a frame. Sources: vendored
    pl_mpeg (MIT, deps/ps3recomp/third_party/pl_mpeg).
  - At the end of the stream: SOURCE_EOS, then STOP_TRANSITION, then OPENED.
  - On PC (`F360_MOVIE_DIR=work\movies`) the opening movie plays through its 1,804 frames with correct pictures
    (work/run/mv7), and the game carries on.
- **xSDK lessons applied** (from the Cuphead360, Spire360, crab360, Balatro360 and isaac360 notes):
  - Cuphead360's `record_forms.py` is the console build's C/C++ compiler launcher (tools/xsdk/record_forms.py).
    The clean build fixed 32 record forms on 64-bit values in 11 files: 16 in cellSpurs.c, plus ppu_fs, ppu_hle,
    sys_ppu_thread and the renderer. The 10:27 XEX had all of them.
  - `-fno-branch-count-reg` and `-fsigned-char` (earlier today).
  - Staging buffers (copy source only) take vulkan4xenon's cached memory type: it reads them on the CPU for DXT,
    at ~18.5 MB/s from the write-combined type.
  - The vertex decompiler's RSX multiply `(a == 0 || b == 0) ? 0 : a * b` is a plain multiply in Xenos mode. On
    xost the `||` was a branch that turned the optimiser off for every vertex shader, and its select lowering
    makes 0 × inf NaN anyway (Xenos multiplies are IEEE). The bundle is about a quarter smaller, and PC frames
    are unchanged (work/run/vkx4).
  - Not done yet:
    - movie and asset reads go through stdio with 256 KB buffers, and file opens cost ~110 ms each;
    - logging still flushes to the asset USB every 50 ms;
    - `thread_local` is emutls (g_active_ctx on every HLE call);
    - newlib's heap isn't wrapped for big blocks;
    - shaders 0005/0006/0021 have unguarded divides (NaN through a select on xost).
- `F360_TEX_LOG=1` logs every texture upload (location, offset, format, size, pitch), first 4,000.
- **Movie sound:**
  - The game's movie set-up (0x32A858) runs between OpenStream and Start. It sets the sound preference (float, 256
    samples, 48 kHz), picks its voice's layout from the channel count the sound formatChanged stored at +0x4B9,
    and creates a voice whose callback (0x329A18 → 0x329908) would pull through SoundAdapterGetFrame. So the sound
    format is announced at OpenStream and on SetPreferredFormat, like the video one.
  - The voice still never asks on the PC host. So when nothing has pulled for 0.3 s of a running movie, cellSail
    mixes the movie's sound into cellAudio's output itself (`g_ps3_audio_extra_mix`, patch 0006). A title that
    pulls keeps it off.
  - PC run mv11: mix peaks 0.2–0.4 through the opening's 60 s, silent after its end.
- **Open: the big-endian test host diverges after the first save.** qemu run mvq1 (400 s) never reached the
  opening movie. After `SAVE complete` and `GetTiledPitchSize(0xA00)` it opened
  `/dev_bdvd/PS3_GAME/USRDIR/Express/Shader/shvar_%d_VS.vpo` / `_FS.fpo` 448 times: loose shader variants with an
  unformatted `%d`, and the disc has no Express folder. The PC opens `Sound/bgm/BGM.nub` at that point. rh6 (before
  today's changes) did the same, so it predates the movie and renderer work.
  - Not the jump tables (the PC's .text reads there are jump-table pages, which the re-host relocates), and not
    the runtime's sprintf (the game imports none: its libc is linked in).
  - Suspect first: the test host's `lvlx` emulation (qemu lacks it; 353 sites, the console runs it natively).
  - The console's f360.log answers it: `Express/Shader` opens there mean it is real.
- XEX restaged 11:39 (SHA-1 3694BAB2…) with the movie sound changes.
- The console CMake's HLE NID table now depends on the runtime sources. It depended on the generator alone, so the
  linux64 build kept the old cellSail names and failed to link.

## 2026-11-18: console renderer (Vulkan backend on vulkan4xenon), pad, audio; shaders converted offline

Staged in `E:\Apps\forever360` (f360.xex SHA-1 5DC5BFBB…, 7.9 MB). Not yet run on hardware.
- **PC reference renderer:** ps3recomp's Vulkan backend now builds on Windows beside D3D12. `F360_RSX=vulkan`
  picks it, it runs headless, and `PS3RECOMP_VK_DUMP=f%u.ppm` with `PS3RECOMP_VK_DUMP_EVERY=n` saves numbered frames.
  It draws the game correctly through the first level (work/run/vk1); D3D12 went black after the movie. It needs
  glslang with the SPIRV-Tools optimizer: `tools\build_glslang_pc.cmd` (the legalization passes remove the HLSL
  front end's local structs, which xost refuses).
- **Xenos mode** (patch 0007; always on the console, `PS3RECOMP_VK_XENOS=1` on PC). `rsx_hlsl_xenos.c` rewrites
  the decompilers' HLSL:
  - combined samplers (`sampler2D`/`tex2D`, glslang's DX9-compatible mode) at binding 16 + unit;
  - one variable a register instead of the `r[]/h[]/o[]/v[]/cc[]` arrays and their clearing loops;
  - only the vertex constants a program reads, gathered into `vp_k[]`; the backend fills the block per draw.
  The descriptor layout is two uniform blocks plus combined samplers at 16..31, the only kinds and bindings
  vulkan4xenon takes. The fixed-function fallback shaders aren't made there (xost refuses their integer compares).
  - Before the rewrite, xost took 0 of the game's 25 programs; after it, 25 of 25 (`tools/xsdk/check_shaders.py`).
  - PC frames in Xenos mode match the reference run (work/run/vkx2, vkx3).
  - Bug found on the way: a vertex program that reads no constants still declares `vp_k[1]`, so posscale sits
    one slot later.
- **Shaders converted for the console (game data, work/shaders/console):**
  - `tools/make_shader_pack.py` packs a Xenos-mode PC run's SPIR-V cache into a table keyed by the HLSL's
    FNV-1a 64 hash (`f360_shader_pack.c`).
  - vulkan4xenon's `build_shaders.py --prefix f360_` compiles each to a Xenos container (`f360_bundle.c`, 34
    entries with the instanced variants).
  - So the console runs neither glslang nor xost. A program missing from the pack draws nothing, and its HLSL is
    written to `shader_misses.txt` beside the XEX. To add it: run the PC build over that scene, remake the pack
    and the bundle, and rebuild.
  - Only 25 programs appeared in 130 s (boot, menus, the first level); later levels may add more.
- **Console host:**
  - The frame clock initialises the backend on its own thread (1 MB stack) and presents on flips, paced like
    pc/main.cpp.
  - `RSX_VK_DISPLAY`: vulkan4xenon is linked in, presents through a VK_KHR_display surface, and does no
    per-frame readback.
  - Checked statically: all 90 Vulkan functions the backend loads exist in vulkan4xenon's table. The 8 KB
    vertex block check is skipped in Xenos mode (vulkan4xenon's uniform range is about 4 KB; the gathered block
    is at most 256 registers).
- **Pad:** `XamInputGetState` in cellPad (`F360_XSDK`): A Cross, B Circle, X Square, Y Triangle, Back Select, the
  triggers as L2/R2, and rumble through `XamInputSetState`.
- **Audio:** cellAudio's 256-sample block is one frame of xsdk's render driver (`xsdk_audio_*`). Submitting
  waits for a free slot, which paces the mixer at 187.5 blocks a second. Fixed on the way: guest PCM was byte-swapped
  unconditionally, which is wrong on a big-endian host.
- **Build:** `-fno-branch-count-reg` (the xsdk GCC's counted-loop bug) and `-fsigned-char` on the console sources.
  `tools/xsdk/fetch_deps.sh` fetches vulkan4xenon (2901d33) and glslang-xenon into /opt/forever360-xsdk/deps.
- **Movies:** 16 PAMF files, 3.3 GB, copied as they are. No build has FFmpeg, PC included: cellVdec delivers no
  pictures and the game carries on past the opening movie, so the console takes the same path. Converting them to a
  cheap codec for the console is the next data job once frames show on hardware.

## 2026-11-18: first console boot test staged (no video, input or sound yet)

`tools/xsdk/build_console.sh xsdk` builds `f360.xex` (7.1 MB). Staged in `E:\Apps\forever360`: f360.xex,
EBOOT.elf (work/elf, SHA-1 90DA1101…), rehost.bin, and `disc\PS3_GAME\...` (the whole PS3_GAME, movies included).
The log is `f360.log` beside the XEX (stdout and stderr go there too).
- **Console build:**
  - xsdk thunks (`rehost_xsdk.S`): the 32-bit host ABI; host r2 saved and restored.
  - The 49 record forms are rechecked on the whole register (`rh_platform_patch`).
  - Guest ranges are reserved before the heap (`xsdk_title_preheap`, xsdk patch 0001). The heap is capped at 48 MB
    (patch 0002). `vm_commit` commits pages as the runtime allocates them.
- **Memory:**
  - The PC run's `[memstat]` VRAM lines show where the title touched RSX local memory: +0 .. +0x05570000 in pieces
    (71 MB) and +0x0D900000 .. +0x0D940000. The console commits +0 .. +108 MB and +0x0D800000 .. +0x0DA00000 at
    boot, instead of the 218 MB up to the high-water mark. A level that writes past +108 MB from PPU code would
    stop the console (no fault handler): the PC run of a level must check the spans first.
  - `.bss` from 19.3 to 12.9 MB: the SPU function registry is sized for the game's 3,074 functions (16,384, was
    262,144) and the lwmutex table 8,192 slots (was 65,536), both on `F360_CONSOLE` only.
  - Estimate at the title screen: image ~28 MB, heap 48, boot commits ~122, user memory 177, stacks up to 32, HLE
    heap ~4: ~410 of the title's 480 MB.
- **Not there yet:** the renderer (RSX → Xenos), pad and audio backends (the console build uses the NONE ones),
  movie decoding (no FFmpeg on the console: cellVdec delivers callbacks without pictures).
- ps3recomp patches regenerated: 0005 is now `spu-channels-diagnostics-console-tables`, and `0006-console-port`
  holds the big-endian, memory-map and xsdk compat changes.

## 2026-11-18: the re-hosted game boots on a big-endian test host (M5 core)

`console/`: the re-host core, the runtime built big-endian, the lifted SPU code. Platform linux64 is a ppc64 BE Linux
test host under qemu-ppc64 in WSL (ELFv1, the PS3's own ABI). `tools/xsdk/build_console.sh linux64 f360` builds
it; `tools/xsdk/run_rehost.sh <name> <s> VAR=...` runs it; logs go to work/run/<name>/rehost.log.
- **Runtime, big-endian:**
  - ps3recomp's libs and runtime compile for ppc64 BE (`f360_rt`). `ps3emu/endian.h` swaps are the identity on
    big-endian hosts.
  - `PS3RECOMP_PAD_NONE` and `PS3RECOMP_AUDIO_NONE` give hosts with no device.
  - The SPU side: `SPU_BSWAP32` is the identity on BE. `tools/spu_lane_rewrite.py` routes every u128
    `_u16[]`/`_u8[]` index through `SPU_H16`/`SPU_B8` (ps3types.h; identity on LE, ^1/^3 on BE): 145 indices in
    spu_helpers.h, and the lifted SPU images at build time.
- **Re-host core** (console/rehost):
  - `tools/rehost_scan.py` writes work/rehost/rehost.bin: 336 stubs, 392 sc, 23,098 descriptors, 356 jump-table
    slots. All counts match the lifter's.
  - `rehost.c` loads the segments (data window from 0x004B0000, as on the console), copies the code to the pool and
    patches it:
    - stubs → `std r2,40(r1); r0 = NID; bctr rh_hle_thunk`;
    - `sc` → per-site trampolines that keep everything but r3;
    - descriptor code words and jump-table slots get + delta.
  - `rehost_glue.c` supplies what ps3recomp's lifted-code scaffold did: identity `vm_base = 0`, accessors, thread
    entry (`g_ppu_thread_entry_trampoline`), `ppu_guest_call`, `ps3_indirect_call`, and `lv2_syscall` over
    `lv2_try_syscall`. ppu_hle.cpp, ppu_fs.cpp and ppu_sysprx.cpp are reused with a generated `ppu_recomp.h`
    (`tools/rehost_header.py`: the lifted header's prelude, byte swaps made casts).
- **Bugs found on the way:**
  - The syscall thunk must restore the guest's r2: code after `sc` doesn't reload it as it does after a stub.
  - qemu lacks the Cell's `lvlx` (353 sites; no lvrx/stvlx/stvrx). The test host emulates it in trampolines
    (aligned lvx + lvsl/vperm against zero); the console runs it natively.
  - HLE C code runs on the guest's stack, and savedata overflowed a small one: guest stacks get +1 MB in the console
    build (`F360_CONSOLE`), and the main stack is 4 MB.
- **Result (run rh6):** 120 s under qemu with the game's own code, the BE runtime and all lifted SPU programs and
  jobs. Boot notices, save data created (`SAVE complete`), about 20 frames a second inside the emulator.
- **Console next:**
  - xsdk thunks: the 32-bit host ABI, host r2 saved and restored.
  - 32-bit-mode fixes: the 49 record forms get CR0 from the full 64 bits.
  - Memory regions: none at 0xC0000000–0xDFFFFFFF on the console, and commit as allocated.
  - Compat headers, and a renderer.

## 2026-11-18: the hang after the loading screen fixed (SPURS job chains)

Diagnosed with `F360_STACKS_AT` (pc/main.cpp: suspends each other thread, unwinds its host stack, prints RVAs) and
`F360_HLE_RING`/`F360_HLE_RING_TID` (patch 0002: the last 256 HLE calls).
- **The main thread** blocked in `cellSpursEventFlagWait` on 0x11B12500. Its frame loop calls `cellSpursRunJobChain`
  twice on chain 0x11B12600 and then waits on flag 0x11B12500 or 0x11B12400, alternating. Job image 9
  (kfjob_00561F80) sets both flags with GETLLAR/PUTLLC (`F360_ATOM_WATCH`, patch 0005).
- **Cause:** ps3recomp's `jc_start` dropped a run that arrived while the chain was still being walked. Fix (patch
  0003): remember it (`s_jc_pending`) and walk again; the re-check after clearing `running` closes the hand-over
  window.
- **Fixed on the way:**
  - JOBLIST (op 6) was skipped. It now runs the `CellSpursJobList` (numJobs, sizeOfJob, eaJobList); the scene chain
    uses it.
  - Job sizes are now rounded to 16 in tools/lift_spu_jobs.py: descriptors hold sizeBinary in 16-byte units, so the
    0x5888-byte job 0x541900 is a 0x5890-byte image at dispatch.
  - `SPURS_NO_CHAIN_EVENTS=1` (to become run_pc's default): upstream posts a synthetic "job N done" into every
    queue attached with cellSpursAttachLv2EventQueue (a Tokyo Jungle and GT5P heuristic). Katamari's sound decoder
    owns queue 2 and called handler N through an empty table.
- **Now:** no blocked waits in 240 s, about 213,000 draws. The display shows black after the loading screen, so
  rendering into the visible buffer is missing somewhere in ps3recomp's D3D12 path (PC only; the console needs its
  own renderer anyway).
- **Console port, first look:** the runtime is 5.5 MB of C and C++ in 320 files.
  - Byte swaps go through `ps3emu/endian.h`, plus 155 direct swap sites in 18 files.
  - Win32 calls appear in 43 files, but ps3recomp's POSIX path (`win32_compat.h` over pthreads and mmap) fits
    xsdk's newlib + pthreads.

## 2026-11-18: PC build past the boot notices, save creation and the opening movie, into 3D

Runs work/run/boot6–21 (`tools/run_pc.ps1`, hidden; PAD_SCRIPT for input).
- **SPU:**
  - `PORT_SPU_INPUTS` lifts the two embedded SPU ELFs: the GCM job server (82,632 bytes) and the sound engine
    `bnusCoreSpu` (102,284).
  - The 10 SPURS job binaries ("JOBCRT Ver11", raw images entered at LS 0) aren't ELFs.
    `tools/lift_spu_jobs.py` wraps each as an SPU ELF at base 0, lifts it with ps3recomp's `build_spu_workloads.py`
    into work/spu_jobs, and registers it under its raw-binary FNV-1a-64, the fingerprint job dispatch computes.
    Sizes come from (start, size) word pairs in the data segment (table at 0x6B611C).
  - No SPU program is dropped any more.
- **SPURS queues, three fixes** (patch 0003):
  1. `cellSpursQueuePopBody(queue, buffer, isPeek, isBlocking)` was unimplemented, so it returned CELL_OK without
     data. The game talks to its sound engine (task 1) by pushing a `STAT` command and popping replies until
     `END `.
  2. ps3recomp's push is off unless `SPURS_QUEUE_PUSH=1`; run_pc.ps1 now sets it.
  3. **Queue header layout:** the SPU side reads the element size at +0x08 and the buffer at +0x10 (a doubleword).
     The evidence is bnusCoreSpu's GET at 0x172BC and PUT at 0x16AA4, built from the line GETLLAR'd to LS 0x80.
     Upstream wrote size at +0x10, depth at +0x14 and buffer at +0x18, so the task's DMAs went to EA 0x20 with size
     0 (`[mfc] REJECTED`).
  - Now each command wakes the task and each reply pops as `END `.
- **Save data** (patch 0004, `F360_SAVEDATA_FIRMWARE_CBRESULT`): the callback's ERR_NODATA must end AutoLoad2 with
  CELL_SAVEDATA_ERROR_CBRESULT. The game switches on (result − CBRESULT) over CBRESULT..0x8002B408. Upstream returned
  NODATA, which AutoLoad2 then mapped to CELL_OK for flOw, and the game looped through "Recovering data..." 370
  times. Now: no data, then "create save data?" Yes, then AutoSave2 writes the save.
- **Input:** the notices wait for a press (the star is the prompt). The save dialog needs LEFT, then CROSS for Yes.
  START skips the opening movie, after which the game goes on to Movie/OsEn/MAIN_01.pam.
- **Movies:** cellSail's HLE decodes nothing. Start completes, then the player drops to OPENED, and Katamari calls
  PlayerStart again each update until START skips. Proper playback belongs to M9 (PAMF → converted offline).
  Unresolved cellSail 0x69793952 is `cellSailPlayerUnsubscribeEvent` (events 4, 5, 7, 8, 9, 10), harmless.
- **3D:** after the movie it drew the King of All Cosmos and a loading screen with the mushroom spinner
  (work/run/boot21/frames).
  - **Then presents stop** about 50 s into the run, with no crash report: the next blocker.
- **Open:** dynamically rendered dialog text shows only some glyphs (e, s, o), probably the glyph texture's updates
  not reaching the D3D12 texture cache (to try: TEX_NOCACHE=1). Unresolved: cellFontGetVerticalLayout,
  cellFontInitLibraryFreeTypeWithRevision, cellSpursTaskAttributeSetExitCodeContainer, two cellL10n NIDs
  (0xF9B1896D, 0x2AD091C6).
- `PS3_HLE_TOP_N` (patch 0002) lists more than the top 10 imports. The build script now skips patches already
  applied, applies those that apply cleanly, and warns if the checkout has newer edits.

## 2026-11-18: PC build boots to the autosave notice; two TOCs; jump tables are the only .text reads

- **First boots (work/run/boot1–3):**
  - The game ran its C runtime start and then failed in `malloc`: the heap pointer came from TOC slot r2−0x42EC
    with r2 = 0. That gave null-page traffic, then endless recursion in `func_0043B230` and a stack overflow.
  - The focus watcher showed no foreground change during the run (work/run/focus_boot1.log).
- **The EBOOT has two TOCs:** 0x005CAD48 (10,213 functions) and 0x005DAC64 (6,134, 0x154EC8–0x4B2588, the libc,
  allocator and libraries side). Linker stubs switch between them (`std r2,0x28(r1); addis/addi r2,+0xFF1C; b`).
  - So r2 matters more here than in a one-TOC title, where a stale slot usually holds the right value anyway.
- **Cause, found with the F360_ENTRY_CHECK build:** ps3recomp's fast path for `sys_lwmutex_lock` and
  `sys_lwmutex_unlock` (`hle_fast`, registered in ppu_sysprx.cpp) returned before the import stub's
  `std r2,0x28(r1)`. The caller's `ld r2,0x28(r1)` then read the fresh frame's 0.
  - Fixed by `tools/ps3recomp/patches/0002-hle-fast-path-toc-save.patch`.
  - That build (`tools/build_pc.cmd trace`, pc/build-trace) checks r2 on every lifted function entry:
    `tools/instrument_lift.py` redefines `PPU_MM_SNAP`.
  - `tools/toc_reload_check.py` also showed that all 17,241 lifted r2 reloads after direct calls follow a stub that
    saves r2.
- **Boot 4:** 60 s and over 10,000 draws. It stops on the autosave notice (drawn right, fonts included), with three
  SPU programs dropped for lack of lifted images (82,632, 102,284 and 4,688 bytes). Next: `PORT_SPU_INPUTS`.
- **`.text` as data (C1's open item), answered for boot:** 29 trapped pages, all inline switch jump tables (relative
  words after a `bctr`, the base loaded from a TOC slot). 28 matched the pattern directly; the long table at
  0x4432C0 was checked by hand. No other code read `.text`.
  - **Console consequence (M5):** the re-hosting tool repoints each dispatcher's table-base TOC slot at the `.jit`
    copy (guest + 0x82080000). The table read and the computed `bctr` target then both land in the pool, and the
    window still starts at 0x004B0000. The lift found 356 dispatchers.
  - Still to see: gameplay paths may reach other tables, so the trap stays on in PC runs.

## 2026-11-18: M2 started: the PC reference build

- **The phase 1 lift had no `--hle-stubs`**, so every firmware call would have run a raw import stub. Re-lifted with
  `tools/lift_ppu.ps1`: `--hle-stubs work/loader/EBOOT/EBOOT.imports.json --code-end 0x4b536c` (end of the import
  stub section, the last executable one).
  - Result: 22,687 functions, all 336 imports as `ps3_hle_call`, 277 MB in 8 TUs. The old lift was 1 GB because
    read-only data was lifted as code.
- **ps3recomp:** upstream sp00nznet (de4f090) in deps/ps3recomp, not ratchet-tod-recomp's fork (Re-TeRo17, branch
  tod-1.3).
  - The fork adds lifter speed options (`--nonvolatile-locals`) and Tools of Destruction hooks and native paths.
    A reference build wants the general runtime.
  - The fork is fetched as remote `tero` for when we need its fixes.
- **Project:** pc/ (from ps3recomp's templates/project, changes marked "forever360"). Built by `tools/build_pc.cmd`:
  VS 2022 x64, clang-cl 22.1.8, Ninja, Release.
  - The lifted TUs use ratchet's flags (`-march=x86-64-v3`, `-fwrapv`, no contraction, no math errno) and sit in an
    object library with a job pool of 3, because each TU needs several GB.
  - `/MAP` names crash RVAs.
- **Test runs never take focus:** `tools/ps3recomp/patches/0001-hidden-window.patch` adds `PS3RECOMP_HIDDEN_WINDOW=1`,
  which shows the window off-screen with `SW_SHOWNOACTIVATE`, `WS_EX_NOACTIVATE` and outside the taskbar. Both
  backends otherwise create `WS_VISIBLE` windows at default positions, and Windows activates those.
  - `tools/run_pc.ps1` runs hidden, with `PS3_MUTE` (the game's audio path runs, silent output), `PAD_NO_KEYBOARD`,
    `PAD_SCRIPT` for input and `CELLMARK_DUMP*` for frames.
  - Patch files must be written with `git diff --output`: PowerShell's `Out-File` turns them into CRLF and they stop
    applying.
- **`.text` trap (C1's open item):** `F360_TRAP_TEXT=1` makes guest 0x00010000–0x004B1FFF no-access after the load
  and logs the first access to each page with its host RVA (pc/main.cpp).
- **SPU:** first boots run the game's SPU programs in ps3recomp's SPU interpreter. Lifting them (`PORT_SPU_INPUTS`)
  comes with M3, since C2 needs native timings.

## 2026-11-18: probe A run 2: C1 met, re-hosted code 102x faster than lifted C

Log: work/probe_a/console2/probe_a.log.
- **Low memory before xsdk's first malloc** (from the pre-heap hook): 0x00010000 +0x60000 is committed read-write
  (private, its own allocation), and everything from 0x00070000 is free. So the 384 KB block is the kernel's or
  XAM's, made at launch, and no title can have it. The claim of 0x00010000–0x00810000 was refused (0xC0000018). The
  fallback, 0x004B0000–0x00810000, was granted, and the heap then started at 0x00810000.
- **Loading:** the code segment went in from 0x004B0000 (the first 0x4A0000 bytes left out), and the data segment
  went in whole. The code copied into the `.jit` pool at 0x82090000, with guest-to-host delta 0x82080000.
- **Correctness:** the re-hosted 0x2537b0 returned through the thunk and wrote the same object as the lifted C, word
  for word. Its output: matrix index 2 at +0x210 has scale 0.015 on the diagonal and translation (1.5, −2.25, 3.0,
  1). The flags word at +0x390 went from 0x10 to 0x14 (bit 0x4 ORed in, so repeated calls rewrite the same output).
- **Timing over 100,000 calls each:** re-hosted 170 ns a call (about 545 cycles for about 190 guest instructions,
  thunk included); lifted 17.4 µs, so the ratio is 101.9.
- **Why the lifted version is that slow:**
  - It compiles to 2,726 instructions with 453 stores and 628 loads, plus 40 out-of-line calls to ps3recomp's VMX
    helpers (`vmx_vmaddfp` ×32 at 128 instructions each, `vmx_vaddfp` ×8 at 148).
  - Those helpers move each lane between bytes, integer and float registers through memory, which stalls on
    load-hit-store every time on Xenon.
  - So about 8,000 executed instructions at about 7 cycles each.
- **Decision confirmed:** re-host the PPU code on the console. Lifted C stays for the PC reference build and as the
  per-function fallback.
- **Open from C1:** does the game read `.text` as data? It would have to for the 0x00010000–0x004B2938 gap to
  matter; M2 traps it on PC.

## 2026-11-18: probe A run 1 on the console: window refused; run 2 staged

- Log: work/probe_a/console1/probe_a.log. `NtAllocateVirtualMemory(0x00010000, 8 MB)` from `.preinit_array` returned
  0xC0000018 (STATUS_CONFLICTING_ADDRESSES). At `main`:
  - 0x00010000 +0x60000 committed read-write, an allocation that isn't the heap;
  - 0x00070000 +0x10000 committed, the heap's first 64 KB (a malloc returned 0x000702F0);
  - 0x00080000 +0x1D460000 reserved, the rest of the heap's 468 MB reservation.
- **Cause, the heap:** `xsdk_start` calls `xsdk_lock_init`, whose `malloc` makes `sbrk` reserve all the title's
  free memory at the lowest address the kernel has, before the preinit array runs. A title can't run anything
  earlier without changing xsdk.
- **Fix:** `tools/xsdk/patches/0001-title-preheap-hook.patch`, a weak `xsdk_title_preheap()` called first in
  `xsdk_start`. The build script applies it to forever360's own xsdk checkout and rebuilds libxsdk.a. Titles without
  the hook are unchanged.
- **The 384 KB at 0x00010000:** xsdk's init before preinit makes no allocation of that size (GPU memory comes from
  `MmAllocatePhysicalMemoryEx`), so it's probably the kernel's or XAM's, made at launch. Run 2 maps low memory
  from the hook, before any xsdk allocation, to tell.
- **It doesn't block re-hosting:** 0x00010000–0x004B2938 is the ELF header and `.text`, which runs from the `.jit`
  copy. Read-only data starts at 0x004B536C. The guest window only needs 0x004B0000–0x007F97A0 plus scratch,
  provided the game never reads its own code as data. The PC build (M2) can check that by trapping data reads of
  `.text`.
- Run 2 (staged 2026-11-18, same folder; run 1's log renamed probe_a_run1.log) claims 0x00010000–0x00810000 from the
  hook, else 0x004B0000–0x00810000, loads only what falls in the window, and copies the code into the pool from the
  file.

## 2026-11-17: console probe A built and staged (M1, condition C1)

- Sources: probes/probe_a (main.c, rehost.S, glue.cpp, CMakeLists.txt). Build: `tools/xsdk/build_probe_a.sh` in
  the CTR360-XSDK distro (own xsdk checkout `/opt/forever360-xsdk/deps/xsdk` at 9e6de98, shared toolchain
  `/opt/ctr360-xsdk/toolchain` read only). Game-derived input: `tools/probe_a_prepare.py` → work/probe_a.
- Staged to `E:\Apps\forever360`: probe_a.xex + the user's decrypted EBOOT.elf (read at run time; the XEX carries
  no game code). The log lands beside it as probe_a.log.
- What it checks: window at 0x00010000 (8 MB) claimed from `.preinit_array`, before the first malloc; the EBOOT's
  segments loaded there; the whole code segment copied into a 6 MB `.jit` pool at 0x82090000 (guest→host delta
  0x82080000); guest function 0x2537b0 called through `rehost_call` (r2 = guest TOC) vs ps3recomp's lifted C of the
  same function; outputs compared word by word; 100,000 calls of each timed.
- Lifted C of 0x2537b0 (752 bytes of PowerPC) compiled to ~10.9 KB with the xsdk GCC at -O2: about 14x. The whole
  game lifted would be ~70 MB of code against a 32 KB L1 instruction cache per core.
- Host thunk keeps LR and host r2 in its own frame. Facts it relies on (xsdk docs/HARDWARE.md): the console never
  writes within 1348 bytes below r1 (PS3 red zone is 288); the 360 convention passes 8-byte slots in r3–r10.
- Lifted sources contain cp1252 bytes in comments: read them as latin-1. The lifted prelude needs `mulhd`/`mulhdu`
  in place of `__int128` on the 32-bit target, and its `vm_read*` names are also function-like macros.

## 2026-11-17: phase 1 done, phase 2 started

- Report: docs/FEASIBILITY.md. Recommendation: go, with conditions C1–C5. The user asked to proceed into phase 2 on
  a go or conditional go without a separate review stop.
- **Decision (proposed in the report): re-host the PPU code instead of lifting it to C for the console.** Reason: the
  PPU and Xenon run the same instructions; the census found 49 record forms, no r13 use, standard float VMX only.
  ps3recomp's lifted C (context struct in memory) would stall on Xenon's load-hit-store. The PC reference build still
  uses ps3recomp's lifted C.
- Game data lives in `Katamari Forever [BLUS30336]/` in the project folder (the brief said `game/`).
- RPCS3 `--decrypt <file>` decrypts one file per call, headless, without taking focus (focuswatch logs
  work/focus_decrypt*.log). Decrypted EBOOT: work/elf/EBOOT.elf; firmware modules: work/fw/*.prx.
- RPCS3 `--headless` with a savestate path does not boot it (log stops after "Mounted /app_home"); gameplay
  measurements came from the user playing with work/probe/play_config.yml (their own config, GETLLAR busy wait 0).
- RPCS3 runs write `F:\downloads\rpcs3\log\RPCS3.log`; the root RPCS3.log is a stale 2025 file.
- RPCS3's SPU cache (`cache/BLES00658/.../spu-*-tane.dat`): records are be u16 crc, be u16 size in words, be u32 LS
  address, then the words.
- Embedded SPU code in the EBOOT: ELF `gcl_gcm_scene2_client` at file 0x53A180, ELF `bnusCoreSpu.elf` at 0x554500;
  10 SPURS jobs (`JOBCRT Ver11` at 0x528db0, 0x529eb0, 0x530730, 0x531930, 0x537230, 0x5391b0, 0x54e4b0, 0x54fa30,
  0x551fb0, 0x553230; binary starts 0x30 earlier). The job at vaddr 0x547200 is used by MonoMan; 0x541900 by
  MapData. Table of (binary, size) pairs at vaddr 0x6b611c.
- xSDK facts that shape the design (azahar360/external/xsdk docs): code runs only from image sections (`.jit`
  section, `xsdk_code_flush`); `MAP_FIXED` refused; newlib heap reserved by the kernel at 0x00070000; titles run in
  32-bit mode; LR keeps only its low word across interrupts; the title has 480 MB of pages.
