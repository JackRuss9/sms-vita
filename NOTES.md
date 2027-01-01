# Working notes (state of the port)

Where the Vita port stands and what is being chased, so work can pick up
from here in a new session.

## Works
- Boots from the disc image to the title, file select and the airport
  stage; controls; saves (ux0:data/sms/save).
- Renderer on vitaGL (Cg shaders generated in
  sms-port/platform/gx/src/gx_shader_vita.inc; first-time shader compiles
  are cached in ux0:data/sms/shader_cache).
- Skinned characters on the GPU (after the index rounding fix below); the
  CPU path (gx_render.cpp vitaCpuSkin) stays as a fallback.
- Shadows (GXSetDstAlpha): written by the fragment shader as a uniform
  (u_dstalpha), since the Vita has no constant blend factor (vitaGL rejects
  GL_CONSTANT_ALPHA and keeps the previous blend state).
- Sound: DSP HLE mixing on its own thread, output by sceAudioOut (BGM port,
  32 kHz, 512-frame buffers, thread sms_audio on core 2; platform/audio/ai.cpp,
  open_vita_audio). Untested on the Vita yet.
- FLUDD: R full press, rear touch held = light press (SMS_VITA_SOFT_R 0-3,
  vita_pad.cpp). Home screen pictures in vita/livearea/ (the user's
  choice, Nintendo artwork, in git since bf7021e+1; make.py for others). Touch debug tools need SMS_VITA_DEBUG_TOUCH=1.
- sms.log's second line names the commit built.

## Open problems
1. FIXED (index probe): on the Vita, int() in a shader rounds to nearest
   (halves to even), so the generated int(x + 0.5) read row x+1 of the XF
   block for every index but 0: skinning, texture matrices (heat haze, the
   balloon's "B"). Now int(floor(x + 0.5)); confirmed on the Vita. Skinning
   is on the GPU again (SMS_VITA_CPU_SKIN=1 or debug view 1: on the CPU).
2. FIXED (confirmed): file select sea (white with teal streaks): NOT the overlay draw (that
   was a wrong guess). Draw 143 of frame 495, the sea's additive sparkle
   layer (two scrolling I4 256x256 textures, mipmapped), computes alpha as
   (255 + a*b) * 2 and relies on the 8-bit wrap (254 + 2ab), so it is only
   dark where a*b is about 1: very sensitive to the texels. vitaGL took no
   level data and built the smaller levels by averaging, while the game's
   own levels are made-up (effect mips): the averaged ones wash the sea out.
   Now the game's levels are written over vitaGL's (glTexSubImage2D after
   glGenerateMipmap + sceGxmTransferFinish): the near sea is right on the
   Vita. vitaGL ignores MAX_LEVEL/MAX_LOD, so its levels past the game's
   last one (averages) made a white band in the distance; they are now
   point-sampled reductions of the game's last level.
3. Performance (main work now). Measurement switches: SMS_GX_SCALE (0.5-1,
   lower internal resolution), SMS_VITA_NULL_GL=1 (CPU only), SMS_OS_SPIN_US
   (scheduler spin, default 100; 0 never spins); the perf line '(swap)' is
   the time in vglSwapBuffers (GPU wait). Before: Delfino ~7-9 fps, Main
   thread busy ~55%, T2-T12 4% each, gx ~68% of which copies ~40%.
   Test results (Delfino, 16:9, build 5f08ada): baseline 6.4 fps, Main 78%,
   gx list ~68 + gx post ~40 ms of ~146 ms, (swap) 0.2 ms: NOT GPU-bound.
   SMS_GX_SCALE=0.75: 6.9 fps (+8%). SMS_OS_SPIN_US=0: no change. NULL_GL
   crashed at the title (not looked into). So the CPU side of GX (790 draws a
   frame: our translation + vitaGL's per-draw cost) is the bottleneck. Next:
   SMS_VITA_GL_THREAD=1 (gx_glthread on the Vita: vitaGL calls on another
   core) and a profile (SMS_VITA_PROFILE=1 ./build.sh).
   SMS_VITA_GL_THREAD=1 (pthreads in gx_glthread on the Vita; libstdc++'s
   own threads are off there and forcing them on crashed): works, no gain;
   the GL thread is ~5% busy, so vitaGL itself is cheap.
   Profile (build 27c4999, instrumented, main thread, Delfino): perform list
   90%; J3D draw buffers ~30%; GX: onStateChange/flushBatch ~22%, FIFO parse
   (pipePut/pipeRun/parse) ~17%, writeBP ~16%, callDisplayList ~15%, writeXF
   ~11%; hit checks, enemies, Mario ~8% each; switch_to (waiting for the
   emulated CPU) ~5% self; uploadUniforms 2.6% self; hashBytes ~6% self;
   monoSeconds 1.4% self (the detailed timers, on since vita_perf turned
   them on every report: now only with SMS_VITA_PERF_DETAIL=1, and
   monoSeconds uses sceKernelGetProcessTimeWide).
   Zones (build 3253cc8, inclusive, Delfino, ~790 draws): flush 67 ms
   (program 6.6, glstate 3.3, textures 7.7, uniforms 8.5, stream 13.5,
   draw 22.3), dl replay 23 (x1180, likely holds nested flushes), dl check
   9.4, copy 11, decode 4.7; BP writes 31k, CP 17k, XF words 42k a frame.
   Zones are now exclusive (nested ones pause the outer), with arena and
   stream counters.
   Exclusive zones (21bbea4, Delfino, ~790 draws): draw 22, stream 13.5
   (1.95 MB a frame: almost all the XF block, 3.2 KB x ~590 dirty draws),
   copy 11, uniforms 9, dl replay 8.7, textures 8, program 6.5, dl check
   6.5, flush own 5.7, decode 4.6, glstate 3.1 ms. vitaGL puts the CPU-written
   GPU data (our ring, its per-draw uniform pool) in UNCACHED RAM unless
   vglUseCachedMem: hence slow streaming. SMS_VITA_CACHED_MEM=1 (ae74421):
   no gain (5.6-6.4 fps, stream still ~12 ms, draw ~20), left off.
   Then: XF memory as four uniform buffers (xfp positions/texture matrices
   1 KB, xfn normals 0.5 KB, xfq post 1 KB, xfl lights 0.6 KB; BUFFER[n] ->
   binding n via vita/vitagl-patches/0003), each streamed only when its
   section changed (markXfMemDirty(addr) sets a bit per section).
   Result (4ca4d6c, no glitches): stream KiB 1938 -> ~780 a frame, stream
   12 -> ~7 ms; Delfino a steady 6.0-6.2 fps (about +3%).
   Next: vitaGL's HAVE_VERTEX_LAYOUT_CACHE (was off: every draw hashed its
   vertex attributes to find the patched vertex program), 32 entries.
   The airport-like stage 15 scene (~120-180 draws, 9-12 fps): Main only
   35-45% busy and copies 35-55 ms a frame (3 copies): the CPU waits for
   the GPU there, so that scene is GPU-bound (SMS_GX_SCALE should help).
   bf7021e (layout cache): draw 22.5 -> ~21 ms; fps the same (6.17).
   Frames sit at ~162 ms with the stages at ~150: port_vi_frame_wait gives
   a late frame's lower-priority threads up to a quarter frame (8.3 ms at
   30 fps, held until the next interrupt after it) via port_os_run_lower,
   and at 6 fps every frame is late. Measured now as "(frame wait)" and
   "(late yield)" in the perf line; SMS_VI_LATE_YIELD=<fraction> (default
   0.25) to test 0.
   Shader compiler failures (log of 1471c7d, Delfino -> Bianco Hills): a
   7-stage fragment shader with three indirect stages failed with "fatal
   internal error", and every shader after it failed the same way (the "M"
   graffiti, the episode select's pieces, then a crash in Bianco Hills,
   pc link 0x812f9716 in that build, not symbolized). Now each indirect
   offset is computed once before the stages (shorter programs), and
   vitaGL restarts the compiler after a failure and retries once at -O2
   without fast maths (vita/vitagl-patches/0005).
   0ff2be9 fixed it (user: the graffiti, the episode select's Shines and
   Bianco Hills all work, no crash).
   Save state pictures came out empty on the Vita: GXPC_ReadXFB read the
   frame without waiting for the GPU (vitaGL waits only when the read
   framebuffer is the one in use). Now glFinish first, through the copy
   target's framebuffer; sms.log logs each picture's size and average
   colour, and a state whose picture does not decode.
   22aebcb log: "picture: 0 bytes" with no picture line: gx_savestate_
   overlay.cpp was only built with SDL2, so on the Vita the weak
   GXPC_SaveStateThumbnail was null. Now built on the Vita (pictures only,
   no toast) and kept by -Wl,-u.
   Note: "move (x4.0)": at ~6 fps the game runs ~4 simulation ticks a drawn
   frame; rendering (gx list ~73 + gx post ~42 ms) is what costs.
   Older: ~10 fps at the airport, ~18 at the file select. EFB copies
   take ~30% of GPU-side time, "unk3C" ~25 ms; draws ~20%.
4. Movies play fine with sound (user, SMS_SKIP_MOVIES off); the screen dimmed
   during them: sceKernelPowerTick every 60 frames now (vita_gl.cpp swap).
   copy write-backs off, EFB peeks stubbed (sun flare).

5. FIXED (untested): crash on getting FLUDD. Data abort in vitaGL's
   glBeginQuery from executeCopy's pixMetricResume: vitaGL has 128 query
   objects and glGenQueries leaves the name unset when they are used up. A
   pixel metric the game cleared and did not read kept one query per EFB
   copy. Now the pending queries are folded in every 32, and counting stops
   if no object is left. Symbolizing a dump: the main module's text loads
   at 0x81052000 while the ELF's is at 0x81000000, so ELF address = PC -
   0x52000; read the .psp2dmp (gunzip) THREAD_INFO (0xc8-byte entries, stop
   reason 0x30004 = data abort, PC at word 30) and THREAD_REG_INFO (tid,
   r0-r12, sp, lr, pc, cpsr); return addresses: odd words on the stack.

- Save states: Up + R / Down + L (vita_pad.cpp); on the Vita written
  synchronously from live memory (savestate.cpp, no 40 MiB copies). The
  global ranges are link addresses; the Vita loads the data segment elsewhere
  (link ~0x81520000, loaded 0x81600000), so the first save read unmapped
  memory and crashed. Now moved by port_savestate_anchor's offset (the table's
  reserved field, written by tools/savestate_ranges.py).

## Dual core (render thread), after mh3-wii's lessons
Why: Delfino ~146 ms a frame on the Main thread, ~108 of it the GX layer
(FIFO parse, BP/XF writes, display-list replay, flushBatch), cores 1 and 2
nearly idle; the GL-thread test showed vitaGL itself ~5% of a core, so a
GXM backend alone would gain little. MH3's speed comes from not emulating
GX at all (native draw producers, fixed shading models, offline shader
bank) and from a render thread fed by frame packets.
What (sms-port platform/gx/src/gx_dualcore.cpp, SMS_GX_DUALCORE /
SMS_VITA_DUALCORE, default on, Vita only):
- After 3 display copies the GX API stops executing: like the display-list
  recording path it writes BP/CP/XF commands into the pipe's buffer, and the
  pipe stops parsing (inline vertex writers fill it directly). Pointers the
  hardware would read from memory (array bases, texture images, copy
  destination, display-list calls) and TLUT data go in as host operations
  (opcode 0x02: length, function, payload), run in command order.
- The buffer goes to the render thread (core 1; the game's thread is pinned
  to core 0) at each display copy, or at 256 KiB between API calls; the
  render thread parses it (runChunk keeps a command split across parts) and
  draws/presents. The game waits only if it is a whole frame ahead.
- The API's read-modify-writes and getters use a copy of the register file
  (s_front in gx_api.cpp) updated by the API alone: the SDK's shadow-state
  semantics (display lists no longer feed it, as on the GameCube).
- Draw sync tokens: the render thread queues them with the pixel count since
  the last GXClearPixMetric (taken there, as the pollution counters read it
  in their callbacks); the callbacks run on the game's thread at the next
  frame end. GXDrawDone/GXWaitDrawDone, EFB/XFB reads, save state loads,
  texture overrides and shutdown wait for the render thread (dcSync). EFB
  peeks on the Vita stay stubbed (no wait). GXPC_InvalidateRange from any
  thread is queued and applied by the render thread. Big-endian ranges are
  locked (looked up by both threads).
- The widescreen decomp patches call GXPC_SetHud/HudPaneBegin/HudPaneEnd/
  SetStretch2D/SetWide2D from the game's thread mid-frame; they flush the
  batch and change the render thread's mapping, so they are host operations
  too (first test, f7b21ed: the game's thread drew through vitaGL from
  GXPC_SetStretch2D's flush while the render thread drew: crash in
  sceGxmDraw).
- Second test (4599ffd): from the first stage on, the stream desynced
  ("unknown FIFO opcode" spam, display lists of garbage sizes), then the
  render thread crashed. Cause: GXSetVtxDesc/GXSetVtxAttrFmt skipped writes
  equal to the shadow, but the shadow no longer sees the descriptor and
  formats J3D's display lists set, so the render thread kept J3D's and read
  the next immediate-mode vertices with the wrong size. Now always written
  in dual core (the SDK writes them at GXBegin whenever they were set).
  Display-list calls also carry a copy of the list's bytes (lists rebuilt
  in place for the next frame); the cache keys and write stamps use the
  original address.
- Third test (2087c3d, Delfino): no stream errors, Bianco Hills fine (the
  earlier crash there was a loose microSD). Still ~6 fps: the render thread
  is the limit, 87% busy at ~140 ms/frame (its own CPU ~100 ms; T10, the
  sound mixer, 23% maybe on the same core), the game's thread waits ~60
  ms/frame. Zones on the render thread: copy 31 ms (x8; was 11 on one core:
  EFB copies now wait for the GPU), draw 18, textures 8, uniforms 7, dl
  replay 7, stream 6, flush 5, program 5, dl check 4.5, decode 4. Commands
  ~1.9 MB/frame (display-list copies included). Render thread now on cores
  1-2. Next: why the copies wait (vitaGL scene switches), and the cost per
  draw.
- Profile (b0d7551, Delfino at 50%): the game's thread spent 15% in
  dcSync from GXDrawDone, called by THPPlayerDrawDone at the end of every
  frame (TApplication::proc; the movie player is open in Delfino for the
  plaza's screen, but the GXDrawDone runs in every stage): a full wait for
  the render thread each frame, so the game's next frame never overlapped
  the render thread's drawing ("1.0 syncs/frame"). Now skipped with dual
  core (decomp-patches/zzzzzzzz-vita-92). First try (0b06dbb) still synced
  every frame: the decomp's .c files are built as C++, so the weak hook was
  a C++ name and never resolved; now declared extern "C". The render thread: ~20% idle,
  parse 79% incl. (flushBatch 33%, display-list calls 31%, writeBP 24%,
  writeXF 21%, indexed XF loads 18%, state-list replay 17%, hashing 13%),
  and SMS_GX_ZONES' own timers ~10% (keep it off for fps).
- a157ba8 (overlap on, 0 syncs/frame): plaza 50% 11-12 fps (was 9.8-10.4),
  building 50% ~15 (was ~14); at 50% the game's thread is now the limit
  (render thread ~55% busy), at 100% the render thread (99%, GPU waits in
  copies). The user saw, at 100% only (where the game runs a frame ahead),
  characters and palm trees shift slightly and shadows blink: data the game
  rewrites in place each frame read a frame late. So overlap is a menu
  switch, off by default (GXPC_SetFrameOverlap); off = the per-frame wait as
  before.
- Drawing core, step 1 (experiment): dual core and the GL thread together
  (menu "GL THREAD", next start): the render thread translates GX, the GL
  thread runs vitaGL, so vitaGL's own work moves to the third core. writeXF
  compares and copies an XF memory range at once (one flush, one dirty mark
  per section) instead of word by word.
- GL thread + dual core (ea14665, Delfino 100%): no gain. The GL thread used
  ~5% of a core (vitaGL is cheap); the render thread ran ~60% of the time
  while "100% busy": ~40% of its wall time it waits for the GPU (EFB copies).
  At 100% Delfino is GPU-bound (~140 ms/frame), at 50% the game's thread is
  the limit: the GPU's cost is per pixel (fragment shading, ~4x from 50% to
  100%). The airport intro at 100%: 126 draws and 190 ms/frame, all GPU.
  The cheat menu open costs ~2 fps (its text is a few thousand clears).
- Pixel shaders: the TEV operands from textures, rasterised colours, konsts
  and constants are no longer passed through wrap256 (always 0..255; exact).
  FAST SHADING (menu, next start; SMS_VITA_FAST_SHADING): texels and colours
  not rounded to 8-bit steps, TEV lerps as plain multiply-adds (MH3's fixed
  shading idea; may differ by one step in 255).
- FAST SHADING test (3ac5175, Delfino 100%, dual core, no overlap): off
  ~7.5 fps (render thread ~108 ms/frame), on ~8.2 fps (~97 ms/frame); no
  colour change seen. Now the game's thread is the longer one: stages
  ~92 ms + ~10 ms "(late yield)" (a lower-priority thread, T21 in the log,
  takes the whole quarter frame every late frame) + ~13 ms waiting.
  Next: FAST SHADING=2 (HALF): the TEV in half precision (types TEVF/TEVF3/
  TEVF4 #defined in each program; comparisons stay float); fast mode's
  wrap256 keeps -0.5..255.5 (no 0 -> 255 from a hair below 0) and its
  comparison stages round their operands. Menu "LATE FRAME: BACKGROUND"
  25/10/0% (port_vi_set_late_yield, live).
- Results (83a083f, statue spot in the plaza, 100%): ON+25% ~8.0-8.3,
  ON+0% ~8.5, HALF+0% ~8.4 (half gains nothing on this GPU). Facing the sea
  ~12.3 (game thread the limit: ~65 ms of its own). Bianco Hills 8-9.7
  (game thread ~85 ms, render ~80-90). With 0% the THP movie runs at 30 fps
  and the title's sound is cleaner; plaza music still stutters (frames of
  120 ms). Defaults now FAST SHADING ON and late yield 0. ("Stage 15", which
  I had called the airport, is the title screen/file select.)
- Profile (ca22307, statue spot, profiling build ~4.7 fps). Game thread:
  dcSync (THPPlayerDrawDone waiting for the render thread) 17.6%;
  switch_to 16.7% (descheduled while JASystem's audio thread runs its
  sequencer, ~13% of wall time, serialised with the game as on the one-core
  GameCube); recording GX ~26% self (apiBP/apiCP/pipePut/GXPC_Write8/32/
  dcMaybeSubmit/shadow*, each an out-of-line call per byte or word);
  GXSetVtxAttrFmt(v) 8.4% incl.: every attribute wrote all three VAT words,
  ~15-24 CP commands per J3D shape; mtx_host maths ~6%; J3DMaterial::
  makeDisplayList 14% incl. Render thread (idle ~48% in this build): parse
  51%, writeBP 19%, flushBatch 15.5%, callDisplayList 12%, hashBytes 7.5%.
  Changes: gx_api records with the inline writers (GXPC_Put8/16/32) and an
  inline length check before dcMaybeSubmit; GXSetVtxAttrFmtv folds the list
  into A/B/C and writes each once.
  Ideas next: frame overlap made safe (snapshot what the render thread reads
  from game memory: indexed matrix loads, CPU-written vertex arrays) would
  overlap game (~90 ms) and drawing (~100 ms); the audio thread's ~13%.
- Risk: data the game rewrites every frame without double buffering can be
  read a frame late (flicker); compare with SMS_VITA_DUALCORE=0.
- Perf line: "[vita] dual core: render thread N% busy, ms/frame; game
  waited ms/frame; KiB/frame of commands; syncs/frame".
- Texture bind memo (gx_texture.cpp, s_bindMemo + s_texEpoch): the textures
  zone at the statue 9.0 -> ~6.8 ms per frame; fps unchanged (statue ~9.5,
  sea ~14.5 at 4:3 75%).

## Direct GXM (option 1), stage 1: where vitaGL's draw time goes
- At the statue the render thread spends ~22 ms per frame inside vitaGL's
  glDrawElements (~900 draws, ~24 us each). vita/vitagl-patches/0006 splits
  it: vitaGL's set-up (shader/texture/uniform binding, vertex streams) and
  the time inside sceGxmDraw, which is long only when a GXM ring or the
  parameter buffer is full and the CPU waits for the GPU. Perf line:
  "[vita] vitaGL per frame: draw set-up X ms, sceGxmDraw Y ms, N draws".
- GPU BUFFERS (testing menu, next start; SMS_VITA_GPU_BUFFERS=1/2/4): the
  VDM/vertex/fragment/USSE rings x2 or x4 and a 32 MiB parameter buffer
  (default 16 MiB) via vglSet*BufferSize before vglInitExtended.
- Result (GPU BUFFERS x1/x2/x4, statue): set-up ~16 ms, sceGxmDraw ~4 ms,
  fps the same with every size: the GPU does not hold the CPU back; the cost
  is the CPU's work per draw.
- Stage 2 (vita/vitagl-patches/0007, DIRECT DRAW in the testing menu, on by
  default, switchable while playing): vitaGL's vertex layout cache had 32
  entries for the few hundred program/vertex-format pairs of a frame (a miss
  rebuilds the layout, hashes it and may patch a vertex program); now 1024
  (256 sets x 4) hashed. Fragment programs are kept per program and blend
  state (a blend change patched a new one each time). Draws go through
  glDrawRangeElements with "any index" as the end, so vitaGL never scans the
  indices for the highest one. The perf line counts layout misses, vertex and
  fragment patches and index scans per frame.
- Result: DIRECT DRAW on: vitaGL set-up 16.3 -> 4.5 ms at the statue, ~1100
  rebuilds/scans a frame -> 0, render thread 104 -> 92 ms; statue 8.9 -> 9.9
  fps, sea 14.5 -> 15.1.
- Profile after it (statue, profiling build): the game thread is ~80 ms of its
  own work (actors, hit checks, animation, matrix maths; recording GX ~10%)
  and waits ~15% for the render thread; the render thread's cost is spread
  over the GX layer (display-list checks and replays, BP/XF state writes,
  flushBatch, uniforms, textures). With both threads near 80-90 ms the statue
  tops out near 12 fps unless the game thread gets faster too.
- SMS_VITA_O3=1 ./build.sh (build-o3/): everything at -O3 instead of -O2,
  to see whether the compiler buys the game thread time.
- -O3 vs -O2: the same (statue 11.1-11.9 vs 10.5-11.5, sea ~15.3): kept -O2.
  With SMS_GX_ZONES off the statue is ~1 fps faster than with the zones.
- DL REUSE (testing menu, on, switchable while playing; gx_api.cpp): dual
  core sent every GXCallDisplayList's bytes through the command stream, copied
  twice on the game thread (~1.8 MB a frame). Now copied once (dcHostOp2), and
  a list called again with its memory unwritten since it was last sent (the
  write stamps: cache flushes, DMA, DVD) goes as its address; the render
  thread keeps each address's last bytes (24 MB at most).
- UNIFORM CACHE (testing menu, on, switchable; gx_render.cpp): uploadUniforms
  first gathers its inputs (~100 words: TEV/konst registers, fog, indirect
  matrices, XF registers, texture sizes, ...) and returns when they equal the
  program's last ones.
- Result: DL REUSE + UNIFORM CACHE: statue 10.9 -> 11.5 fps, sea 15.7 ->
  17-18; commands 1.8 MB -> ~0.4 MB a frame; no glitches seen.
- FRAME OVERLAP on top: statue 12.3-14.5, sea 18.9, but palms, shadows, the
  "M" graffiti and sometimes characters shook (the sea did not). First fix
  (overlap only): GXLoadPosMtxIndx / GXLoadNrmMtxIndx3x3 / GXLoadTexMtxIndx
  read the matrix from the game's array on the game thread (the arrays 12-15
  as GXSetArray last set them) and send it as an immediate XF load.
- Result: no shaking seen with the matrices read on the game thread; statue
  ~12.1-12.3 fps (11.5 without overlap), sea ~18.9. FRAME OVERLAP is now on
  by default (menu and SMS_VITA_FRAME_OVERLAP).
- Program choice cached by generation (gx_shader.cpp, with UNIFORM CACHE):
  writeBP/writeXF bump g_shaderGen when a register buildKey reads changes;
  shaderForCurrentState returns the last program while it is unchanged
  (draws apart only by matrices or textures skip buildKey and the lookup).
- GL THREAD on: slightly slower (statue 11.9-12.1 vs 12.1-12.3, sea ~18 vs
  ~19): off. The program-choice cache: no visible change.

## Towards a J3D-level renderer (the mh3-wii approach)
- Why mh3-wii is far faster: its renderer (Aurora) hooks the game's own engine
  and draws models natively (vertex data on the GPU once, shaders made ahead,
  per frame only matrices and material values). Here the game's J3D emits GX
  commands each frame, and the render thread parses them, replays display
  lists, decodes ~190k vertices and uploads them again.
- Measurement build (decomp-patches zzzzzzzz-vita-94): perf stages "(J3D
  draw)" (J3DDrawBuffer::draw), "(J3D calc)" (J3DModel::calc: matrices,
  envelopes, CPU skin deform) and "(J3D view)" (J3DModel::viewCalc) on the
  game thread; J3DDrawBuffer::draw marks its commands (GXPC_MarkJ3D) and the
  render thread reports "J3D on the render thread: ms per frame, vertices".
- Result (statue): game thread (J3D draw) 18.6, (mat DL) 5.6, (J3D calc) 3.5,
  (J3D view) 2.8 ms; render thread: J3D 42 of ~82 ms, 158k of 194k vertices.
  Sea: (J3D draw) ~7, render J3D ~18 of 35 ms. But "(J3D draw)" also holds
  the game's sound code: the interrupt checks at GX calls (sound preemption)
  run it there; and the render thread's J3D vertices are mostly cached runs
  already on the GPU (the arena), so its J3D cost is per-draw state work.
- Next measurement: "(irq turns)" (port_irq_check: time handed to interrupts
  and the threads they woke) and the zones split into "inside J3D".
- Audio: the Vita's output keeps 4 blocks (70 ms) queued, not 3: a Shine
  (the fanfare's mixing at ~54% of a core) ran it dry at 52 ms.
- Result: "(irq turns)" 17-20 ms a frame at the statue, 1100-1500 checks
  that found work: ai_poll re-kicked the check at every check point while the
  DSP mixer worked on a frame (~40% of the time), so each GX call polled every
  interrupt source and the scheduler. LEAN IRQ CHECKS (testing menu, on,
  switchable): no re-kick while the mixing thread is busy; dsp_hle's
  worker_poll kicks when a frame's last subframe is done.
- Result: checks that found work 1200-1500 -> ~37 a frame, (irq turns) 18-20
  -> 13-14 ms (the rest is the game's sound code itself); sea 19 -> 19.5 fps;
  but the sound stuttered (Bianco Hills): subframes mixed without the mixing
  thread (render_subframe when the caller cannot block) then waited for an
  unrelated kick. Now the re-kick is skipped only while a subframe is queued
  for or being mixed by the mixing thread (job.inflight).
- Result (Bianco Hills): with it on (irq turns ~12-13 ms vs 18-21 off, fps
  ~0.5 higher) the sound stuttered more to the ear, though the output never
  ran dry: off by default, kept in the menu.
- Goop bug (since the start of the port): after goop was cleaned, Mario
  still slid on it and burned. The game cleans goop on the GPU: each pollution
  layer is drawn, stamped and copied from the EFB into its own texture
  (GX_CTF_R8, MarDirectorInitECT), whose bytes TPollutionLayer::isPolluted
  reads on the CPU. The Vita had copy write-backs off (each waits for the GPU),
  so the map in RAM never changed. GOOP READBACK (testing menu, on): one-channel
  8-bit copies are written back (synchronous read, encoded on the CPU).
  Result: the goop works, but ~5 fps less (glReadPixels on the target being
  drawn does sceGxmFinish). Now the goop's write-backs read the copy
  texture's memory (vglGetTexDataPointer, linear RGBA8, rows ALIGN(w, 8) * 4)
  without waiting, from the third copy to a place on: an earlier frame's
  copy, a frame or so old; the GPU keeps sampling its own copy texture.
  Result (build 3d1593e): no cost in Delfino, but in a goop level still
  9-10 fps with it on against 12-14 off (the render thread ~100% busy): the
  CPU reads GPU memory slowly, and every layer was read whole every frame.
  Now nothing is written back: the game's only reads of the maps (isPolluted
  and cleaned, one texel each) go through GXPC_GoopTexel (decomp patch
  zzzzzzzz-vita-95), which reads that texel from the copy texture's memory
  (a table the render thread fills per copy, from the third copy on; a map
  not copied for 4 frames falls back to RAM). The counters (goop left) use
  GPU pixel metrics, not the map.
- The 70 ms audio queue did not stop the Shine stutter: the queue had grown to
  its 157 ms maximum already and still ran dry at the moment Mario touches
  the Shine (for later).
- Next by the result: sceGxmDraw large -> buffers / fewer, bigger draws;
  set-up large -> our own GXM draw path for the TEV programs (prebuilt
  vertex/fragment programs per shader key, uniforms written straight into
  sceGxmReserve*DefaultUniformBuffer, no GL state tracking).

## Options (env.txt)
- SMS_ASPECT=stretch: the 4:3 picture over the whole screen.
- SMS_WIDESCREEN=16:9: a wider view (EFB 854x528; works, ~15% slower at the
  airport: 8.5-9 fps instead of 10-11).
- Controls: Cross A, Circle B, Square X, Triangle Y.

## Debug tools on the Vita
- Rear touch pad: cycles debug views (squares top-left): 0 normal,
  1 GPU skinning, 2 CPU skin to a non-default row, 3 no indirect offsets.
- Front touch (SMS_VITA_DEBUG_TOUCH=1, or FRAME CAPTURE (FRONT TOUCH) in the
  testing menu): traces the next frame to ux0:data/sms/gx_trace.txt, with
  pictures (gx_trace_*.ppm: copies, the EFB after draws sampling a copy, the
  final EFB; rows top first) and texture matrices.
- sms.log: perf every 5 s, skinned matrix index histograms.

## Building
WSL: ./build.sh (deps into deps/, sms-port patched from
patches/sms-port/0001-build-for-the-ps-vita.patch), VPK in build/sms.vpk.
To change sms-port: edit in sms-port/, then regenerate the patch:
  cd sms-port && git add -N decomp-patches/ platform/gx/src/gx_shader_vita.inc \
    platform/gx/src/gx_dualcore.cpp \
    && git diff > ../patches/sms-port/0001-build-for-the-ps-vita.patch && git reset -q
- 4:3 test (21dffa6; fps statue/sea/Bianco): 16:9 100% 8.3/12.9/8.2-9;
  4:3 100% 8.7/13.4/8.6-9.6; 4:3 75% 9.7/13.7/9.2-9.6; 4:3 50% 9.9/13.5-14/
  9.8-10. Below 75% nothing changes: the game thread (~95 ms) is the wall,
  waiting only ~5 ms for the render thread at 4:3 75%.
- Maths: the Vita build already uses float multiply-adds (not the Gekko's
  single rounding) in platform/mtx and MSL; but the paired-single helpers of
  mtx_ps.inc (L, S, madds0, muls0...) were out-of-line calls (in the
  profile). Now always_inline: identical results, less call overhead.
- "SOUND IN DRAW WAITS" (testing menu, live; GXPC_SetYieldInWaits): in dual
  core GXDrawDone/GXWaitDrawDone (THPPlayerDrawDone every frame) waited for
  the render thread holding the emulated CPU; now, with it on, the wait is cut
  in 1 ms slices and port_os_yield_wait (port_os_run_lower) delivers
  interrupts and runs the other game threads between them, as GXDrawDone
  sleeps the caller on the console. JASystem's sequencer (~13% of wall time,
  serialised with the game) then works during the wait instead of
  interrupting the game later. Not in dcFrameDone's wait (inside GXCopyDisp).
  True concurrency (the sequencer on its own core while the game runs) would
  need the emulated OS to run two threads at once: not attempted.
- Sound in draw waits test (a833b75, 4:3 75%): statue 9.4-9.6 either way,
  sea 13.3 -> 13.5-13.9, Bianco 9.6-9.8 -> 9.8-10.3; music fine. Now ON by
  default.
- Profile caveat: the profiling build compiles with -finstrument-functions,
  which instruments inline functions too (out-of-line copies with enter/exit
  hooks): tiny helpers (mtx_host::L/S, hashRotl, GXPC_Put32, setField) look
  far costlier there than in the normal build. Read its self times of small
  functions with care; the always_inline of a833b75 changed nothing real.
- Profile at 4:3 75% (plaza): game thread switch_to ~20% (other game
  threads, sound), dcSync 15.5% (6.8% of it now other threads),
  TConductor (enemies, NPCs) 21%, J3DModel::entry 12% of which
  J3DMaterial::makeDisplayList 11% (every visible material rebuilds its
  display list every frame unless its packet is locked), J3DModel::calc 8%,
  hit checks 7%, J3DDrawPacket::endDL 6.5%.
- Normal logs: "Main" (the game's host thread) is only ~50% busy at 4:3 75%
  while waiting ~8% for the render thread: the rest it is switched out or
  preempted. THREAD LAYOUT (testing menu, next start; SMS_VITA_THREAD_LAYOUT):
  1 moves the DSP mixer (~30% of a core) to cores 1-2; 2 also pins every
  game thread's host to core 0 and switches without spinning.
- THREAD LAYOUT test (2e74708, 4:3 75%, fps statue/sea): 0: 9.4-9.9/13.1-13.5;
  1: 9.8-9.9/16.7-16.9 (game thread's own stages much shorter: last tick
  9 -> 3.6 ms, gx list 18.5 -> 12.6 at the sea; Main 55% -> 68%: the DSP
  mixer had been taking the game's core); 2: 9.9/12.9-13.1 (no spinning on
  one core is worse). At the statue with 1 the render thread is the wall
  (94% busy, ~96 ms/frame). Sound: best with 0, more stutter with 1 and 2
  (the mixer waits behind the render thread on cores 1-2), much less with
  the testing menu open (the menu costs the render thread ~100 ms a frame,
  the game waits, and the sound gets its turns: the stutter is the game
  thread starving the sound). Now layout 1 also raises the mixer to
  priority 65 (above the render thread, below the output thread's 64).
- Layout test 2 (abfc6e0, 4:3 75%, statue/sea): 0: 9.4-9.9/13.5-14.9;
  1 (mixer priority 65): 10.2-10.5/17.5-17.9. Spraying water costs little fps
  but the music stutters more; the user hears more stutter with 1 even so.
  Likely cause: the emulated OS switches threads only at OS calls; the game's
  drawing runs tens of ms without one, so JASystem's thread (woken by the
  AI/DSP interrupts) waits for its turn. "SOUND PREEMPTION" (testing menu,
  live; GXPC_SetPreemptPoints): GXBegin, GXCallDisplayList and
  GXLoadPosMtxImm call port_irq_check, as interrupts would preempt the game
  there on the console.
- Sound preemption test (03a0187, 4:3 75%, statue/sea): layout 1 off
  9.4-10.5/16.1-17.5, on 9.4-10.5/14-16.5; layout 0 off 9.4-10.2/13.1-13.7,
  on 8.2-9.2/10.2-12.5. The music "really much better" with it on in both.
  Defaults now: thread layout 1, sound preemption on.
- Menus drawn into a bitmap (redrawn only when what they show changes) and
  put on the screen as one textured quad (GXPC_DrawVitaPanel ->
  drawOverlayPanel's Vita path: a Cg program over s_copyVao, the GL cache
  invalidated): the clears cost the render thread ~100 ms a frame.
- "(mat DL)" stage (decomp-patches zzzzzzzz-vita-93): the normal build's time
  in J3DMaterial::makeDisplayList from J3DJoint::entryIn, to size the J3D work
  without the profiler's distortion. With SMS_GX_ZONES=1 the render thread's
  zones show where its time goes, also undistorted.
- Zones (2cc0a43, 4:3 75%, statue): render thread ~100 ms/frame, ~900 draws:
  draw 21.8 ms (vitaGL's draw call), textures 9.0, uniforms 8.4, dl replay
  9.5, dl check 7.5, flush 6, program 5.6, stream 6, glstate 3, decode 3.9,
  copy 6 (GPU waits): ~65 us a draw. "(mat DL)" only ~5 ms of the game
  thread's ~75 (so the J3D material work is worth little). Menu: ~10 fps
  open as closed. Next: direct GXM (Aurora's lib/gxm) for the per-draw cost.
- bindTextureMap: per-unit memo (same registers, gen and s_texEpoch: bumped
  by invalidations and EFB copy changes) skips the lookups; not for palette
  formats, replacements or overrides.


## J3D renderer, stage 1: measuring the J3D draw as it is now
- The last zone measurement (2cd17f0) predates DL REUSE, UNIFORM CACHE, FRAME
  OVERLAP and DIRECT DRAW, so where a J3D draw's time goes now is unknown;
  the renderer's design depends on it (state replay vs. vertex decoding vs.
  the game thread's recording).
- Added (build after 78dd17c): zone counts "DL calls uncached" (lists run
  without the cache: changing every frame, e.g. CPU-skinned models), "DL
  reused verts" (vertices drawn from cached lists) and "DL state replays"
  (material lists replayed), and every count also split "inside J3D". Game
  thread: "(irq in J3D draw)", the part of "(irq turns)" spent inside "(J3D
  draw)", so the J3D recording's own cost is (J3D draw) minus it.
- Result (dfe9129, statue 10.3 fps / sea 17.5): render thread 97 ms/frame
  at the statue, J3D 54 of it, ~570 J3D draws: dl replay 9.6, draw 7.5, dl
  check 6.1, textures 4.1, stream 4.1, flush 3.8, uniforms 3.2, program 2,
  glstate 1.6, decode only 1.2 (x70): J3D geometry is cached already (189k
  of 194k vertices from cached lists, 18 lists a frame uncached). ~730
  material-list replays a frame, ~26 BP / 32 CP / 55 XF words per J3D draw.
  Outside J3D: "copy" 13-15 ms for 3 copies at the statue (1.7 at the sea).
  Game thread: (J3D draw) 24 ms of which 11.8 the sound code ("irq in J3D
  draw"), (irq turns) 23 ms in all; at the sea the game thread is the limit
  (57 ms/frame: gx list 15, gx post 18, move 10, irq 13).
  Profile (profiling build, ~3 fps, distorted): render thread hashBytes ~17%
  incl., dlReusable ~10%, callDisplayListRefOp 19% incl.
- Why the hashing: J3DDrawPacket::beginDL swaps the material packet's two
  list buffers and J3DMaterial::makeDisplayList rebuilds the list each frame
  (~170 a frame at the statue), so every list address is rewritten every
  other frame: DL REUSE sent them whole (copied) and the render thread
  hashed them.
- MAT DL REUSE (testing menu, on; decomp patch zzzzzzzz-vita-96, gx_api.cpp):
  endDL compares the new list with the last one; when the same, the last
  buffer is kept (swapped back) and GXPC_DlSame marks it known unchanged, so
  GXCallDisplayList sends it by address with a "trusted" flag and the render
  thread's dlReusable skips its hash and write stamps (stamps are per 4 KiB
  page: the spare half and other lists share the page). Any endDL into a
  buffer (GXPC_DlWritten) drops its mark (SDL models share their host's
  buffers; single-buffer ones are left alone). Zone count "DL calls known
  same".
- "copy" at the statue: the goop counters (TPollutionCounterBase, Delfino's
  graffiti) read GXReadPixMetric through draw-sync tokens every frame; the
  port asks for the previous frame's occlusion query, but vitaGL's
  glGetQueryObjectuiv(GL_QUERY_RESULT) ended the current scene and waited
  for every scene sent so far (sceGxmNotificationWait on the newest fence):
  the GPU drained. vita/vitagl-patches/0008: wait only for the query's own
  scene (poll its notification), end the current scene only when the query
  is in it. Zone "query wait" times the port's query reads.
- Result (0f2158b): MAT DL REUSE no gain: only ~16-24 of ~150 rebuilt
  material lists a frame are the same (texture matrices follow the camera);
  statue 10.1-10.5 on and off, sea maybe ~1 fps worse on (the compares). Now
  off by default. No "query wait" at the statue: the copy time is not the
  occlusion queries (0008 kept: harmless, may help goop levels).
- Resolution test (statue, zones on): 100% 9.1-9.3 fps, copy 23 ms; 87% 9.7,
  18; 75% 10.2, 13; 62% 10.5, 9; 50% 11.3, 5.5. The render thread's own work
  stays ~83 ms; the rest of its ~88-108 ms is waiting for the GPU. So the
  GPU takes about as long as the render thread at the statue, ~80 ms of it
  not depending on resolution (per draw / per vertex / scene splits, ~900
  draws, ~195k vertices), and CPU work cut alone is capped there.
- GPU timer (vita/vitagl-patches/0009, started by SMS_GX_ZONES=1): scene_end
  timestamps each scene, a thread polls the scenes' fence; perf line "GPU per
  frame: busy (after the scenes were sent), scenes, longest scene".
  GPU BUFFERS x4 now gives a 64 MiB parameter buffer (x2 32 MiB): a full one
  makes the GPU render a scene in parts whatever the resolution.
- Result (16ed842, statue): the GPU timer says the GPU is busy only ~40 ms
  of each ~100 ms frame at 75% (~27 at 50%), 8 scenes, the longest ~30 ms
  (19.5 at 50%). GPU BUFFERS x4 (64 MiB parameter buffer) changed nothing.
  So the GPU is not the limit; the earlier reading of the resolution test
  was wrong. But the copy wait follows the longest scene (30 ms -> 13 ms,
  19.5 -> 3): something in the copies waits for the main scene to finish.
- Next measurement: vitaGL 0009 also times the GXM calls that can block
  (sceGxmBeginScene for the screen and for textures, sceGxmEndScene,
  sceGxmDisplayQueueAddEntry, the swap's garbage-collector hand-off), and
  the zone "present" splits the screen's drawing and swap out of "copy".
- Result (983f4c9, statue): the wait is in sceGxmEndScene (2-6.5 ms a frame,
  = the "copy" zone); begin scene, display queue, GC hand-off ~0, present
  0.5 ms. GPU busy ~35-41 ms of ~75-85.
- Cause: vitaGL creates texture render targets with scenesPerFrame = 1
  (gxm_fbo_rt_size). An EFB copy ends the EFB's scene and the EFB is drawn
  again in a new scene on the same render target, which GXM makes wait
  until the previous one (the ~25-30 ms main scene) is done on the GPU.
  GPU SCENES (testing menu, next start; SMS_VITA_GPU_SCENES 8/4/1, default
  8 = GXM's most): vglSetupRenderTargetScenesNum(1, n) before vglInit.
- Result (06b91d9): GPU SCENES 8: end scene 1.1 ms a frame flat (1: 2-7.6),
  heavy views (~175k vertices) 12.3-13.3 fps vs 11.9-12.0, render thread
  80-90% busy, the game never waits for it: the game thread is now the
  limit (~75-90 ms: gx list + gx post 40-50, irq turns 15-30, logic ~20).
- SOUND CHECK GAP (testing menu, live; SMS_VITA_PREEMPT_GAP 0/250/500/1000/
  2000 us, default 0): preemptPoint (GXCallDisplayList, GXBegin) checks for
  interrupts at most once per gap. While the DSP mixer works on a frame the
  audio layer re-kicks at every check point (ai.cpp "retry at the next
  check point"), so every GX call ran all interrupt sources and the
  scheduler. Unlike LEAN IRQ CHECKS nothing is dropped, only delayed.
- Result (a67e28f, statue): SOUND CHECK GAP 0/250/500/1000/2000: checks
  that found work ~1100 -> ~280 -> ~230 a frame, but (irq turns) only
  21 -> 18 -> 17 -> 15 ms and fps the same (11.1-11.3; render thread back
  at ~88 ms, both threads ~88 ms). The sound turns are mostly the game's
  sound code itself, not the checks. The user heard stutter at 2000, and
  also at 0 in play and at a Shine. Gap stays 0 (default).
- Object timers (decomp patch zzzzzzzz-vita-97, vita_perf.cpp, with
  SMS_GX_ZONES=1): JDrama::TViewObj::testPerform times each object's own
  perform (nested objects apart) by class (vtable address), with its share
  of the sound turns; "[vita] objects per frame (sms_vita_prof_now at X)":
  the vtables resolve with nm of the normal build (offset from X).
- Result (9c762c2, object timers, statue ~10 fps, own time per frame with
  the sound's share): JDrama::TDrawBufObj (J3D packet drawing) 15.4 (6.8
  sound), TLightWithDBSetManager (model entry, material lists) 10 (2.9),
  TGCConsole2 (HUD) 7.2 (2.2), TMario 6, TMBindShadowManager 5.2 (2.5),
  TMarioParticleManager 4.6, TBaseNPC 3.5 (x241), TMapObjWave 3.2, TMirror
  Actor 2.8, TLightCommon 2.7, TItemManager 2.5, coins 1.7 (x877).
- This round: (1) decomp patch zzzzzzzz-vita-98: GDWrite_u16/u32 read and
  store the cursor once per value (J3D's material lists, ~6.5 ms a frame of
  makeDisplayList at the statue). (2) Every list sent by address is a
  trusted call on the render thread (the game's thread checked it unwritten
  since it was sent whole; the bytes kept there are the recorded ones): no
  write-stamp check nor periodic hash of its bytes, only its vertex arrays
  are checked. An entry that ran uncached (skip) compares its bytes at its
  next reuse (needsHash). Zone count "DL calls known same" = by-address calls.
- Result (748ad0c, statue ~10 fps): game thread the limit (render 77-88%
  busy, game waits 0), (irq turns) 24-31 ms of ~100 (more than in earlier
  runs, 15-22: the sound's load varies). dl check 6 ms as before (the
  trusted calls did not show). The user heard the Delfino intro movie
  stutter a bit (a different movie than before, by story progress); nothing
  in the log beyond the usual "ran dry" at boot.
- Game threads per frame (os_thread.cpp tt_in/tt_out, perf line "game
  threads per frame"): each emulated thread's running time and turns by
  entry function (1 = the main thread), and the hand-overs with the time
  until the next thread ran: is the sound turn the game's sound code or the
  switching?
- Result (f4241ea, statue ~10 fps, (irq turns) 23-31 ms): the game threads'
  times: JASystem::AudioThread::audioproc runs 11-14.5 ms a frame in ~43
  turns; ~97 hand-overs a frame took 7-8.7 ms until the next thread ran
  (~77 us each); the rest (~4-5 ms) is interrupt delivery on the game's
  thread. A hand-over that slow: the woken host on the same core as the one
  that hands over, which spins up to 100 us for its next turn first.
- THREAD LAYOUT 3 (testing menu, next start): the game's thread pinned to
  core 0 alone (port_os_threads_init) and every other game thread's host to
  core 2 (host_entry); those sleep instead of spinning for their turn, the
  game's thread spins up to 2 ms (a sound turn is a few hundred us). They
  still take turns (one CPU emulated). The main thread's time is now counted
  in "game threads per frame" (it showed 0).
- Result (5ca802b, THREAD LAYOUT 3): worse. The sound thread ran 35-46 ms a
  frame (11-14 with layout 1), hand-overs 19-25 ms, statue ~8-9 fps: core 2
  is shared with the render thread and the DSP mixer (priority 65), and the
  game's hosts at the default priority waited there. Now layout 3 also
  gives those hosts priority 66 (below the mixer and output, above the
  render thread, which can use core 1). Default layout stays 1.
- Result (39aa967, THREAD LAYOUT 3 + priority 66): the sound thread back to
  10-12 ms, hand-overs 4.2-5.2 ms (7-8.7 with layout 1), but the render
  thread at 99-100% and the game waiting 18-30 ms for it: statue 9.1-9.6
  fps. No spare core: layout 1 stays. The user heard a small stutter.

## J3D renderer, render thread: SAME-STATE DRAWS
- J3D draws each material's shapes one after another, apart only by their
  matrices (XF memory), yet every flushBatch chose the program, applied the
  GL state, bound the textures and compared the uniforms (~11 ms a frame of
  J3D's at the statue). Now g_drawStateGen is bumped by every state change
  but XF memory (onStateChange; XF memory writes call onXfMemChange, which
  only ends the batch) and by glcInvalidate (copies, clears, overlays); a
  batch with the same gen, texture epoch, vertex format, primitive class,
  screen mapping (xmap, stretch/wide 2D) and scale as the last one drawn
  keeps its program, GL state, textures and uniforms. Testing menu SAME-STATE
  DRAWS (live, on; SMS_VITA_SAME_STATE); zone count "same-state draws".
- Result: the render thread's J3D time fell ~5 ms at the statue; the game
  thread is now the limit there and at the sea.

## Game thread: FAST THREAD SWITCH (fibers)
- With the render thread off the critical path, the statue's game-thread
  frame (~75-100 ms with zones) held 15-31 ms of sound turns: the audio
  threads' own work (11-14 ms), interrupt delivery (4-5 ms) and 80-120
  handovers of ~77 us each (7-9 ms; up to 125 us): one host pthread waking
  another through g_cpu and its condition variable. Core placement did not
  help (layouts 2 and 3 were worse), so the cost is the method.
- Now (testing menu FAST THREAD SWITCH, next start, off by default;
  SMS_VITA_FIBERS=1) every emulated thread is a fiber on the boot host
  thread with a stack of its own. A
  switch is sms_fiber_swap: push r4-r11/lr and d8-d15 on the running
  fiber's stack, store sp, load the next one's sp, pop. switch_to keeps all
  its bookkeeping; an exiting fiber's stack is freed by the next fiber, a
  cancelled or recreated thread's stack at once (it never runs again, which
  is what the host version's cancelled check enforces).
- The perf line's per-host thread percentages put all game threads under
  Main in this mode; "game threads per frame" (per emulated thread) and the
  handover count/time still apply. Object timers key by host thread, so an
  audio turn inside an object's draw counts as that object's "irq" time, as
  before.
- Tested on the PC: an x86-64 Linux version of the switch runs
  platform/os/tests (thread_cancel_test and the new thread_switch_test:
  6 threads of mixed priorities in a message ring with a mutex, FP and
  stack values checked across every call, 20 exit/join/recreate rounds) in
  both modes, -O0 and -O2: no errors; the stress test takes 11 s with host
  threads and 0.07 s with fibers.
- First try on the Vita: crashed at boot. The loader thread (a fiber on a
  heap stack) died inside sceIoLseek: the kernel ends a thread that makes a
  system call with sp outside the thread's own stack. Now the fiber stacks
  are 256 KiB slots (31) in the bottom 8 MiB of the main thread's stack,
  which grew to 16 MiB (sceUserMainThreadStackSize; the game's main thread
  keeps the top 8). Each slot's bottom 256 bytes hold a pattern checked on
  every switch away from it: an overflow is logged ("overflowed its 256 KiB
  stack") and stops the game rather than corrupting a neighbour.
- The testing menu outgrew the screen: menus now show 18 rows and scroll
  with the selection (L/R page), with "N-M OF T" by the title.
- Result (be080b8): Delfino's statue 12.3-13.3 -> 16.5-19.6 fps, the sea
  16.5-16.9 -> 28-30 fps (zones off). Hand-overs: 7-9 ms a frame -> 0.1-0.2
  ms. The statue is now bound by the render thread (99% busy, ~60 ms a frame,
  J3D 33-37 ms of it). FAST THREAD SWITCH is now on by default. The sound
  stuttered a little in the intro movie and a lot at a Shine; the output's
  dry spells were no longer logged once its queue reached the 157 ms
  maximum, so the perf report now has a "sound:" line: dry spells (count,
  total, longest) and the longest wait from an interrupt kick to its
  delivery, with the thread that held the CPU meanwhile.
- Sound gap report, first run (4a2cb86): the waves of the intro camera
  ran dry 36 times in 5 s (291 ms, longest 18 ms), the Shine 48 and 73
  times (up to 1 s in 5 s, longest 46 ms), while the longest wait for an
  interrupt stayed ~16-30 ms, every report, all on the main thread. Each
  17.5 ms block of sound is 7 subframes, each a round trip through the
  emulated CPU (the mixer renders, the audio thread updates the channels at
  its next turn), so a turn every ~2.5 ms is needed; the game's logic
  phases make no GX calls and so offer no check points. Now an interrupt
  check follows every JDrama object's perform (the object-timer hook,
  decomp patch 97): testing menu SOUND CHECKS IN OBJECTS (live, on;
  SMS_VITA_OBJ_IRQ). The "sound:" line also gives the check points the
  longest wait ran between (from, to).
- Frame rate: the Vita build keeps SMS_FRAME_RATE=30 (the game's own; the
  port's 60 runs the logic twice as often, and the Vita cannot hold it).
- SOUND CHECKS IN OBJECTS (c250734): the intro camera's waves no longer ran
  dry (0, was 36 in 5 s; longest wait 2.7 ms, was 16). At the Shine the
  waits stayed short (<= 11 ms) yet it ran dry 42 times in 5 s (527 ms,
  longest 14), with the DSP mixer thread at 76% of a core (25-35%
  otherwise): the mix itself is now the limit there. Its volume ramp
  divided per sample, voice and send ((tgt - cur) * (k + 1) / n), and the
  Vita's Cortex-A9 has no divide instruction (a library call each). Now
  stepped with a quotient and remainder (exact, same truncation); constant
  volumes skip the ramp; the ADPCM decoder looks up ARAM once per 16-sample
  frame, not per sample; the FX delay lines wrap without a modulo per
  sample. Checked bit-exact against the old mixer on 20000 randomized
  subframes (all source types, sends, auto mixer, stops, FX lines) and with
  tests/mixer_regression.
- Result (359055d): the Shine played without a gap (ran dry 0; the mixer
  thread 57% of a core where it had been 76%), the intro too. The sound
  stutter work is done for now; next is the render thread (J3D ~35 ms of
  ~60 at the statue).

## Render thread, from the sampling profile (profiling build, statue)
- Busy time spread wide: DL calls 41% (state replays 21%), flushBatch 36%,
  hashing ~19% (inflated: the profiling build calls hashRotl per word),
  XF writes 15%, vertex decode 10%, texture binds 8%, uniforms 5%, shader
  choice 4%, texture invalidations ~5%, and ~9% in timers with zones off.
- flushBatch's GxTimer read the clock (sceKernelGetProcessTimeWide, a
  system call) twice per flush for the "gx %" figure: now only with
  SMS_GX_ZONES=1 (or SMS_GX_STATS), so "gx %" reads 0 otherwise.
- textureInvalidateRange bumped the texture epoch on every flushed range,
  texture or not; the epoch voids the bind shortcut (BindMemo) and
  SAME-STATE DRAWS. Now only when a cached texture's memory was named.
- New zone counts: "DL hash bytes", "texture hash bytes", "full texture
  binds", "texture epoch bumps" (where the hashing goes).
- Result (4aedfea, zones off): the statue 16.9-17.3 fps (render thread
  57-59 ms, J3D 34-36: no measurable change); the game's thread is as busy
  (~58 ms: logic ~26, GX recording "gx list" + "gx post" ~29, sound turns
  ~12). A second sea spot (not the save state's) ran 22 fps, game-thread
  bound (logic heavier there). Hashing (zones on): DL lists and arrays
  ~270 KiB a frame, textures ~150 KiB: the 30-frame safety rechecks, ~1-2
  ms. Texture binds inside J3D ~20 us each (full path: three hash maps and
  the sampler bind). The two threads now limit the statue about equally;
  what is left is spread thin over the per-draw work.

## Game thread, from the per-thread profile (fibers off, statue and Gelato)
- Main thread: ~37% of its samples under interrupt checks; of that ~14%
  the check machinery itself (irq_check, kicks, pick, runnable, the
  clock), the rest the sound thread's turns. Audio thread: JASystem's
  per-subframe channel updates (TDSPChannel::updateAll, TTrack::mainProc),
  and ~8% of it queuing its buffer flushes (DCFlushRangeNoSync) to the
  render thread as texture invalidations (a mutex each).
- Changes: interrupt checks and kicks read no clock unless SMS_GX_ZONES=1
  ("(irq turns)" and the "sound:" wait then read 0 otherwise: two or three
  sceKernelGetProcessTimeWide calls per delivered check, ~1500 a frame);
  a kick signals g_idle_cv only while a host waits on it (idle_wait); and
  GXPC_InvalidateRange queues/applies a range only when it touches a page
  that holds a cached texture or an EFB copy (markTexturePages, a bit per
  4 KiB page, set before a texture's first hash).
- Also seen: J3D's matrix math (mtx_host's paired-single emulation:
  gMTXConcat, gJ3DWeightEnvelopeMix, gJ3DPSCalcInverseTranspose) and the
  game's hit checks (TObjHitCheck) are the next game-thread items.
- Result (419933e, fibers on): the main thread dropped from ~98% to ~88%
  busy at the statue and Gelato, now render-bound there (statue 17.0-17.4,
  Gelato 15.3-15.6, render thread 98-100%). The sea, main-thread bound,
  rose from 22-23 to 24.4-26.4 fps, and 27.0-27.6 with LEAN IRQ CHECKS on
  (no change at the render-bound spots). With lean checks on, a Shine ran
  dry 8 times in 5 s (74 ms, longest 23 ms; the mixer at 60%), unnoticed.
- Render thread: textures were re-hashed every 8 frames (kRecheckFrames,
  ~150 KiB a frame) and lists with their arrays every 30 (~270 KiB): now
  64 and 120. A texture unit's bind memo now survives the per-frame gen
  bump (GXInvalidateTexAll): it re-checks the entry's write stamps and
  re-hash window directly instead of the full path's three hash-map
  look-ups and sampler bind.
- 100% resolution, 16:9 (the user's target from now on; c2d148e): statue
  ~15 fps with neither CPU thread full (game ~79%, render ~89%): GPU-bound.
  The title screen: the render thread's swap waited ~40 ms a frame and the
  sound ran dry (8-9 times in 5 s): dcFrameDone's "one frame ahead" wait
  (inside GXCopyDisp) neither yielded nor delivered interrupts. Now it
  delivers them every millisecond (waitFor's irqs mode, with SOUND IN DRAW
  WAITS on), without running lower-priority threads.
- GPU timer at 100%/16:9 (4328652, zones on): the statue and Gelato ~70 ms
  of GPU a frame (main scene ~45-50 ms, 8 scenes), the title screen ~43 ms:
  per-pixel cost. The title screen no longer ran dry. LEAN IRQ CHECKS is
  now on by default (menu and SMS_VITA_LEAN_IRQ).
- FAST SHADING HALF at 100% (f4a8d0e): no GPU change (statue ~70 ms,
  Gelato ~68), and its programs compiled far slower (Gelato's stage
  warm-up 14.7 s against 0.3 s): stays ON. The shading's arithmetic is not
  what the GPU's time goes to.
- GPU TEST (testing menu, next start; SMS_VITA_GPU_TEST), a diagnostic:
  1 flat grey pixels (no textures, TEV or alpha test), 2 textures read as
  a constant (TEV and alpha test kept), 3 no alpha-test discard.
- GPU TEST at the statue, 100% (a74354c, zones on), baseline ~70 ms:
  1 (flat pixels) ~36 ms, 2 (no texture reads) ~57.5, 3 (no alpha-test
  discard) ~65.5. So ~36 ms of geometry and passes, ~12 of texture reads,
  ~22 of TEV arithmetic, ~4.5 of discard.
- TEV arithmetic: a register read is wrapped to 8 bits (wrap256: a floor,
  a multiply-add) unless its last write in the program was clamped
  (0..255, where the wrap is the identity): exact, and most of the game's
  stages clamp. The final output likewise.
- Texture census (zones on): "textures by format" lists the cached
  textures' GX formats (count, bytes in the game's memory), to size a
  compressed upload (CMPR as DXT1: 4 bits a texel against 32 now).
- Clamp-aware TEV wraps (3a0120f, zones on): the statue's GPU ~70 -> ~62.5
  ms a frame at 100%. Shader changes cost one slow first load per level
  (vitaGL's shader cache misses: ~250 ms a program instead of ~5: 6-39 s
  per stage once). Census at the statue/Bianco/Gelato: CMPR 127 textures
  (1.9 MiB in the game's memory, ~15 MiB as RGBA8), I4 145, I8 70, IA4 60,
  IA8 46, RGB5A3 55, RGB565 6, RGBA8 2.
- CMPR AS DXT1 (testing menu, next start, on; SMS_VITA_CMPR_DXT): power-of-
  two CMPR textures are uploaded as DXT1 levels (down to 4x4) with
  glCompressedTexImage2D: a reordering of CMPR's blocks (tiles of four
  4x4 blocks, big-endian colours, indices first-pixel-highest), checked
  bit-exact against decodeTexture on random blocks. A texture whose three-
  colour blocks use the transparent index keeps RGBA8 (the GameCube keeps
  a colour there, DXT1 black). Zone count "DXT1 uploads".
- CMPR AS DXT1, first run (6ddba63): a crash entering Gelato Beach. The
  render thread died in vitaGL's allocator under glCompressedTexImage2D's
  second level: vitaGL swizzles each level in with an asynchronous
  sceGxmTransferCopy and the next level reallocates (may move) the
  texture's memory under it. Now sceGxmTransferFinish after each level.
  Its gain at the statue was small (GPU ~62-65 ms against ~62.5): the
  texture reads' cost is not mostly CMPR bandwidth. Kept for the memory
  (CMPR ~15 MiB as RGBA8 -> ~1.9 MiB).
- 6330558: Gelato loads (the DXT1 crash fixed). GPU TEST 1 at the statue:
  ~35 ms at 100%, ~20 ms at 50% (a quarter of the pixels): ~15 ms of
  geometry (resolution-independent) and ~20 ms of per-pixel fixed work at
  100% (target writes, depth, scene stores). So the ~62 ms frame at 100%:
  ~15 geometry, ~20 per-pixel fixed, ~27 TEV and textures.
- BILINEAR MIPS (testing menu, next start, off; SMS_VITA_BILINEAR_MIPS):
  trilinear samplers read the nearer mip level only.
- Gelato at 87% with BILINEAR MIPS (4ed4e91, zones on): 11.6-11.8 fps,
  GPU ~50 ms but the render thread 100% busy at ~85 ms a frame: there the
  render thread is the limit (J3D 55 ms; dl replay 13 ms for ~950 state
  replays; 46k BP, 23k CP, 57k XF words a frame). The user saw no
  artefact from BILINEAR MIPS.
- State replays: a BP op of a register with no side effects (bpPlain) whose
  value the register already holds is skipped in dlReplayState before
  calling writeBP. Zone count "BP writes skipped".

## J3D-level renderer (the rewrite), step 0: the census
- Plan: J3D's models drawn natively, in stages behind a testing-menu
  switch, the GX path the fallback for anything not handled: 1. rigid
  models (scenery: shapes whose matrix groups are all single-matrix,
  J3DShapeMtx), materials as precompiled programs; 2. multi-matrix
  (skinned) models; 3. material animations and effects.
- decomp-patches zzzzzzzz-vita-99 (on 96's J3DPacket.cpp), with zones on:
  per frame, materials (TEV stage and texture-coordinate counts), material
  lists rebuilt and how many were the same as last frame's, shapes
  (CPU-skinned ones), their rigid and multi-matrix groups and list bytes.
- Census results (e262b324, zones on, 100% 16:9), per frame:
  statue ~230 materials, ~560 shapes, rigid groups ~490 (~1 MiB of lists)
  against ~140 multi-matrix (~0.2 MiB); Bianco Hills ~215 materials (130
  of one TEV stage), ~510 rigid groups, ~100 multi; Ricco 130-200
  materials, 200-370 rigid groups; Gelato ~475 materials (320 of one TEV
  stage), ~410 rigid (~0.8 MiB) and ~200 multi-matrix groups. No CPU-
  skinned shapes anywhere. Material lists rebuilt 30-65 a frame, most the
  same as the frame before. Rigid geometry is ~80% of the list bytes
  everywhere: stage 1 covers most of the work.
- But the statue at 100% is GPU-bound (GPU ~62 ms, render ~60 with zones
  off): the rewrite helps Gelato (render ~85-90 ms, J3D 55: dl replay 13,
  dl check 4.6, draw 8, stream 5, flush 3.2, program 2.4, uniforms 2.4,
  textures 2; GPU ~61) but the statue needs GPU work too.
- BILINEAR MIPS off at the statue (93b1cf8e): GPU 59.6-63.8 ms, as with it
  on: no measurable gain; left off (the original filtering).
- GPU: vitaGL's STORE_DEPTH_STENCIL forces every depth buffer to be loaded
  and stored whole at each scene's start and end: the EFB's (needed: the
  game keeps depth across copies) but also each copy target's hidden depth
  buffer, the screen's (DF32M_S8) and the post passes'. ~8 scenes a frame.
  vita/vitagl-patches/0010 adds vglFramebufferDepthScratch(fb, on): that
  framebuffer's depth is neither force-loaded nor force-stored. LEAN DEPTH
  (testing menu, next start, off; SMS_VITA_LEAN_DEPTH) sets it for copy
  targets, the screen and the post/FSR framebuffers.
- GPU TEST 4: texture copies (not the screen's, not clearing ones) are
  skipped, to measure what the scene splits cost (effects go stale).
- LEAN DEPTH results (5731c95, zones on, 100% 16:9): statue GPU 62.0-63.5
  ms off, 60.7-61.9 on; the sea 48.2-49.1 off, 46.8-47.4 on (~1.5-2 ms,
  ~3%); nothing looked wrong (statue, sea, Bianco's goop). Now on by
  default. GPU TEST 4 (copies skipped, the sea goes black): statue ~59.5,
  sea ~45.7: all the scene splits together cost only ~3 ms of GPU, so they
  are not where the GPU time goes (shading and texturing ~27 ms, per-pixel
  fixed work ~20, geometry ~15).
- With zones on the render thread (80-87 ms at the statue and Gelato) is
  the limit; with zones off the statue's render thread and GPU are ~60 ms
  each. The rewrite's ceiling at 100% is then the GPU's ~16 fps in heavy
  views; more needs GPU savings (shaders) or a lower/dynamic resolution.

## J3D-level renderer, stage 1: PACKET REPLAY
- The census showed rigid scenery is most of the work, and the render
  thread spends its time per draw spread over the GX emulation (list checks
  and state replays, BP/CP/XF parsing, flush set-up), not in one place. The
  first step works at the level of J3D's material packets rather than
  reimplementing materials: decomp patch zzzzzzzz-vita-9A brackets each
  J3DMatPacket::draw with GXPC_PacketBegin(this)/GXPC_PacketEnd() host ops
  (only with the option on, dual core).
- gx_fifo.cpp, render thread: the first time, a packet's top-level commands
  are recorded as they run (bytes, the display-list entries called with
  their version, each batch drawn: its arena runs and the BP registers the
  packet had set by then, as (register, value) pairs). Not recordable: raw
  list calls, inline vertices, batches with streamed vertices, copies,
  tokens, TLUT loads by BP, texture invalidation, unknown host ops, state
  lists that call lists, two batches ended by one non-draw command.
- Next time, each command is compared with the recording as it arrives (an
  XF memory load's payload, matrices and lights, is not compared: it runs).
  CP and XF writes, indexed XF loads, arrays, texture images, TLUTs and
  texcoord scale run as usual; BP writes are skipped; a state list runs only
  its CP and XF ops; a draw list only has its entry checked (same version,
  arrays unwritten: dlReusable, trusted). Before the command a batch was
  drawn at, the batch is drawn again (pktDrawBatch -> flushBatch) with the
  recorded registers set. A difference falls back: BP state = the packet's
  start state plus the last replayed draw's registers, the commands since
  that draw run again as usual (kept in s_pkLive), and recording resumes.
  Packets that keep failing are left alone a while (back-off).
- MAT DL REUSE should be on with it: J3D rebuilds changed material lists
  into alternating buffers, so without it a rebuilt list's address
  alternates and its packet never matches.
- Menu: PACKET REPLAY (next start, off; SMS_VITA_PKT_REPLAY). Zone counts:
  packets replayed / captured / packet fallbacks / packets uncacheable /
  packet draws. The perf report now prints all zones (it stopped at 32).
- First run (4a257c1): no packet ever replayed (fallbacks ~100-170 a frame
  at the statue, the rest backed off), so run 3 was slower (render thread
  +10-15 ms recording). Cause: J3DShape::draw sets the draw and normal
  matrix arrays (j3dSys.setModelDrawMtx/NrmMtx -> GXSetArray) for every
  shape, and J3DModel double-buffers those matrices (swapDrawMtx): the
  array addresses alternate each frame. setArrayOp is now run but not
  compared (hostOpKind 4): vertex arrays are checked by the list entries
  (dlReusable), matrix arrays are only read by indexed loads, which run.
  New zone counts say what differed: "packet misses: BP, CP, XF, list
  calls, other ops, list entries, end".
- 7d38d5e: packets replay now (~36 a frame in the intro) but the render
  thread crashed in the intro movie inside SceShaccCg (glCompileShader from
  shaderForStateSlow): replay had asked for shader keys normal drawing
  never does (19 compiles, "program" 13 ms a frame against ~1). Cause: the
  state lists' same-value BP skip (dlReplayState, "BP writes skipped")
  bypassed writeBP, so the recording never noted those registers as set by
  the packet and a replay left them as the previous packet had them. Now
  noted there too. Also a konst-colour write (TEV_REG with bit 23) marked
  the TEV colour register as set: now only the konst slot; pktNoteBP takes
  the value after the mask.
- 98f5ac6 (no crash, nothing out of place): packets replay (statue ~173
  a frame with ~540 batches drawn from recordings; Gelato ~420), list
  checks and state replays inside J3D fell from ~15 to ~3 ms; but J3D on
  the render thread rose 52 -> 59 ms (statue), 56 -> 68 (Gelato): the
  time outside the zones inside J3D went from ~12 to ~31-38 ms, ~60 us
  per replayed packet. Unexplained yet. ~42 packets a frame fell back
  every frame (list calls 28, BP 9, end 4) and were recorded again each
  time.
- Now: a packet that falls back three times running is left to run as
  usual for 8, 16 ... 128 packets' turns (backoff); "packet replay" zone
  covers each packet from its start to its end marker (so its time is the
  packet's cost outside the other zones), "packet fallback" times the
  fallbacks, "packet commands" counts the commands inside packets.
- 28251cf, statue: "packet replay" zone 28.6 ms a frame for ~7800 packet
  commands (~3.7 us each, outside the other zones); Gelato 37 ms. The time
  normal parsing plus list checks and state replays took for the same
  commands was ~27 ms: replaying command by command (cmdLength, pktTop,
  memcmp, the live copy, then the same writeCP/writeXF) cost more than it
  saved; fallbacks were down to ~10 a frame (0.1 ms). Profile (profiling
  build, render thread): pktReplayCmd ~19% of its samples, mostly the CP
  and XF writes it still runs one by one.
- Now pktCompile turns a recorded packet into operations (CP writes and XF
  register writes pre-decoded; XF memory loads and array ops read from the
  stream; host ops; list calls; draws) and the parts not compared (XF
  memory and array payloads). When the begin marker runs and the whole
  packet and its end marker are already in the buffer, parse calls pktFast:
  a few memcmps over the spans between those parts, then the operations,
  then the end state; a list entry gone stale falls back there as before
  and recording goes on from that command. Otherwise (a packet split across
  chunks) it still replays command by command.
- 6952e46 (nothing out of place): statue render 85-87 ms ON against 82-84
  OFF, Gelato 92-95 against 84-87; J3D on the render thread +4 ms statue,
  +8 Gelato. "packet replay" zone still 26 ms (statue, 234 packets) and
  32 ms (Gelato, 470 packets): about +17 us per packet over the normal
  path at both places. Not explained by the zones; counters added for the
  whole-packet path ("packets replayed whole", "packets not whole in the
  buffer") and a profiling-build comparison (OFF/ON at Gelato) asked for.
- Profiling build, Gelato, fast thread switch off, zones off (578bf30):
  both runs ~2.15 fps (the profiling build is game-thread bound there);
  the render thread busy 72.4% OFF against 68.3% ON: replay does remove
  work (callDisplayList 26.5% -> pktFast 27.2% of which 11.8% is its
  draws; writeBP 21.7% -> 12.3%; dlReplayState 17% -> 1.4% plus
  dlReplayStateNoBP 5.3%). The normal-build comparisons were all made
  with SMS_GX_ZONES=1, whose timers moved with the work: to be compared
  again with zones off. Other render-thread items seen: decodeVertices
  ~12% (inline vertices outside J3D's lists) in both.
- dlReplayStateNoBP walked every op of a material list (mostly BP): the
  entry now keeps its non-BP ops apart (opsNoBP, made when first needed).
- PACKET REPLAY, zones off (99c0f65): statue 16.4-17.5 fps OFF (render
  57-61 ms) against ~14.9 ON (65-69); Gelato 15.2-15.4 OFF (~65.5) against
  ~13.6 ON (~73). Slower in the real build: shelved (left in the menu, off).
  The profiling build had said otherwise (its uninlined code makes the
  normal path's per-command work costlier than it is).
- Where things stand at 100% 16:9, zones off: statue ~17 fps, Gelato ~15;
  render thread ~60-65 ms and GPU ~60-62 ms: both limit.

## Ideas from Super Mario Galaxy's Vita port (CBOC-Vita-Lab/galaxy-vita)
- Same kind of port (Petari decompilation, a GX-to-vitaGL renderer "vgx").
  Three cores: game thread, front end (GX commands, state), back end
  (uniform blocks, draw records, vitaGL submission), with the front end's
  unfinished work taken over at a frame's end. Automatic resolution from
  GPU timers (a ladder from 544x388 to 960x544, mostly 640x456; changes at
  pauses and fades). ThinLTO (game thread -12%). Register shadows, a
  register-hash -> shader memo, a seeded shader cache shipped with it.
- Taken here first: RESOLUTION AUTO (testing menu: the value after 50%;
  SMS_VITA_AUTO_RES): vita_perf.cpp's autores thread, every 0.5 s, steps
  100/87/75% from the GPU timer's busy time, the render thread's and the
  frame time (down when the GPU is longest by 4 ms, >85% of the frame,
  below 28 fps, twice running; up when the GPU predicted at the step above
  stays under the render thread/frame or under 30 ms, four times running;
  one step per 2 s at most). The GPU timer now also runs with AUTO; its
  figures add up in gpuPoll for the report and the controller.
- SMS_VITA_LTO=1 ./build.sh (build-lto/): -flto for sms_gx only (the game's
  code stays out: the save-state ranges come from its archive members in
  the link map). Next: the front/back split of the render thread's flush.
- The user is fine without save states if it helps. SMS_VITA_LTO is now
  OFF/GX/ALL: SMS_VITA_LTO=1 ./build.sh -> GX (build-lto/, sms_gx only),
  SMS_VITA_LTO=2 ./build.sh -> ALL (build-lto-all/: -flto for everything
  compiled here, the game's code too). With ALL, savestate_ranges.py finds
  no game data in the map (LTO partitions, not archive members), warns and
  writes no ranges: save states then load the position only (the port's
  portable path), no crash.
- SMS_VITA_LTO=2, first try: "undefined reference to port_fiber_entry"
  (only sms_fiber_start's assembly calls it, which LTO does not see).
  Now used + externally_visible (PORT_ASM_CALLED, GCC).
- RESOLUTION AUTO (38ff2b5): statue stayed 100% (~15.8 fps; render thread
  ~63 ms, no more than the GPU: right not to step), the sea stepped 87 ->
  75% (~25 fps there), Gelato stayed 100% (~15.0, render-bound). No hitch
  reported.
- SMS_VITA_LTO=1 (graphics only): statue ~15.4, Gelato ~14.65, render
  thread a little slower than the plain build (62-68 ms): no gain.
- SMS_VITA_LTO=2: crashed at start (data abort in the main thread right
  after the settings): sceUserMainThreadStackSize is read by the loader by
  name, not by code, so LTO dropped it; the main stack went back to its
  default size and FAST THREAD SWITCH's fiber stacks (bottom 8 MiB of it)
  landed outside. Now it and _newlib_heap_size_user are used +
  externally_visible (SMS_VITA_KEEP).
- SMS_VITA_LTO=2, second crash (6c8b2d3): vita_start's std::string (the
  disc image search) went to the game's operator new (JKRHeap::alloc, no
  heap yet: null). sms-port renames the game's operator new/delete with
  objcopy after building sms_game, and objcopy cannot rename inside LTO
  bytecode. Now (sms-port/CMakeLists.txt, ALL only) sms_game's members are
  link-time optimised together into one plain object (gcc -r -flto
  -flinker-output=nolto-rel), which replaces the archive's members before
  the rename. The save-state ranges still come from libsms_game.a's member,
  so save states should keep working in this build.
- The game's partial LTO link hit a GCC internal compiler error in partitioning (add_symbol_to_partition_1): now -flto-partition=one.
- SMS_VITA_LTO=2, third run (6dac01c): starts, then a data abort in
  TCardLoad::TCardLoad (from TMarNameRefGen::getNameRef, setting up the
  plaza) on an object at 0x837b8114, 4 mod 8: JKRHeap's operator new
  guarantees 4-byte alignment, GCC assumes 8 for the global operator new,
  and with the constructor inlined across files it merged the field stores
  into 8-byte ones. Decomp patch zzzzzzzz-vita-9B: with SMS_VITA_NEW_ALIGN8
  (defined only for SMS_VITA_LTO=2) operator new/new[] ask JKRHeap for 8.
- SMS_VITA_LTO=2 runs (92947d0, the user loaded a save state fine): game
  stages 48.5 ms at the statue (54.5 plain), 49.4 at Gelato (59.1): the
  game's thread 11-16% faster, waiting ~15 ms a frame for the render thread
  (~8 before); fps unchanged (~15.5 / ~15.0): render-bound (62-67 ms).
  The LTO-all build is the main build from now on.

## Render thread split (the Galaxy port's front/back end), step 1
- The GL thread (GL THREAD, gx_glthread) already sends vitaGL calls and the
  stream's copies to another thread in order; tested slower long ago. It was
  never pinned: the render thread ran on cores 1-2 and the GL thread
  anywhere, so they could share a core. Now the GL thread pins itself to
  core 2 (the sound mixer uses ~30-40% of it) and the render thread to core
  1 when SMS_GX_GL_THREAD=1. Next steps if it pays: move the draws' CPU work
  (uniform packing, texture binding, the stream) to the GL thread with the
  GX state it needs.
- GL THREAD pinned (5dd2c97, LTO-all): the GL thread is ~5% busy (vitaGL
  ~3 ms a frame); render thread unchanged (statue ~63-66 ms, Gelato ~67):
  statue ~15.5-15.8 either way, Gelato 14.8 on vs 15.1 off. The render
  thread's time is the GX translation, not GL: a split must move GX work
  with a copy of its state. GL THREAD stays off.
- MAT DL REUSE now on by default (no fps change alone; on in every run since).
- Profiling build: the per-word/byte/vertex helpers are no longer
  instrumented (-finstrument-functions-exclude-function-list), so their
  share is no longer inflated, to plan the split from a truer profile.
- Profile with the small helpers uninstrumented (703ef3d, profiling build,
  Gelato, fast thread switch off): render thread busy 44% of its samples:
  flushBatch 20.5% (46% of the busy time: vitaGL 4.7, stream ~4.5,
  uniforms 2.7, textures 1.7, program 1.6, GL state 1.5, flush itself
  3.4), mostly reached from writeBP/onStateChange (14.9) and writeXF; list
  calls 17.4 (state replays 12.4, including their flushes); parse 4.9 self;
  decodeVertices only 2% (the old 12% was instrumentation). In the real
  build that is ~29 ms of drawing in a ~63 ms render frame.

## Render thread split, the plan
- Step A (this commit): the drawing code (flushBatch, uploadUniforms,
  uniKey, applyGlState, drawXMap, screenExtent, xff/xfMemF, CPU skinning,
  buildKey, shaderForStateSlow, earlyZWritesRejected, genFS(Body),
  bindTextureMap(Full)) reads the GX state through g_draw (= &g): no change
  of behaviour; the place where a drawing thread's copy will plug in.
- Step B: a drawing thread (the GL thread on core 2) runs flushBatch on its
  own copy of the state (g_draw), kept current by the render thread sending
  only what changed (BP/konst/texture image dirty bits from writeBP, XF
  registers, XF memory sections from markXfMemDirty, TLUT loads, texcoord
  scale) with each batch (its own copy of the vertices/indices/segments,
  the 2D placement state, the scale, the state generations). Needs: batch
  buffers apart for the two threads; the same-state/shader/uniform caches
  keyed on the drawing thread's generations; texture invalidations, EFB
  copies, clears and the present also run on the drawing thread in order
  (they share the texture cache and GL state cache with the draws).
- Step B, DRAW THREAD (testing menu, next start, off; SMS_VITA_DRAW_THREAD;
  turns GL THREAD on): gx_render.cpp. The batch is a struct: s_fb (the
  render thread builds it), s_bb (the drawing thread draws a sent one),
  s_cb (what flushBody draws). flushBatch on the render thread writes a
  record (splitWrite): the BP/konst/texture image block, XF registers,
  texcoord scale when they differ from what it last sent (s_sent), the XF
  memory sections markXfMemDirty noted, TLUT bytes loaded (splitNoteTlut),
  whether the state/shader generations moved, and the batch (vertices,
  indices, segments) - posted to the GL thread (glt::postData), where
  splitApply updates its copy (s_gb = g_draw) and its generations
  (g_drawStateGenB/g_shaderGenB: the same-state skip and the program cache
  read them) and draws it with flushBody. Run there in order too: copies
  (executeCopy, after flush + splitSync), texture invalidations, pixel
  metric clears (a draw sync's count: the last one computed, not waited
  for), peeks/EFB/XFB reads and stage loading (synchronous), the HUD layout
  setters, arena writes (bind and map there). Packet replay is off with it.
  Started at the render thread's first flush once the GL thread runs (the
  GL thread idle: g copied whole).
- First DRAW THREAD run (b38e151): the GL thread ran (5% busy) but the
  split never started (no "DRAW THREAD" line): splitMaybeStart also asked
  dcOnRenderThread(), whose pthread_equal(pthread_self(), s_thread) seems
  never to match on the Vita. Dropped (the game's thread only flushes there
  after dcSync, a safe moment too). Plain build (DRAW THREAD off) unchanged:
  statue ~15.9, Gelato ~15.4, nothing out of place.
- Second DRAW THREAD run (1731148): still no split (GL thread 5% busy).
  Cause: gx_glthread's `thread_local bool t_onGl`. libstdc++ on the Vita is
  built without threads, so thread_local is one variable for all threads:
  once the GL thread set it, every thread took itself for the GL thread.
  So GL THREAD never queued anything on the Vita (the render thread called
  vitaGL itself, the GL thread ran only explicit posts: its "5%"), and
  splitMaybeStart's !onGlThread() was never true. Now on the Vita the GL
  thread's id (sceKernelGetThreadId) is kept and compared. GL THREAD's old
  results (no gain) were of a GL thread that did nothing.
- DRAW THREAD's first real run (3b55eae; nothing out of place, goop ok):
  GL thread 70-80% busy, render thread 80-85%; statue 15.3-17 fps, Bianco
  ~20-23, Gelato 13.4-14.5 (15.4 without). The game's thread became the
  limit: every stage 15-25% slower (stages ~58 ms against ~49): the three
  cores now all busy share the memory. The record resent all of XF memory's
  position section (4 KiB) for most draws, and the BP block (1 KiB) when any
  register moved. Input lag in the file select and 41 fps at the level
  select: the render thread could run several frames ahead of the drawing
  thread.
- Now: XF memory sent in the 16-word blocks written (writeXF ->
  splitNoteXfRange), BP registers in the 16-register blocks that differ;
  and at each frame's end (display copy) the render thread waits until the
  drawing thread has finished the frame before (at most one frame ahead).
- DRAW THREAD with block deltas and the one-frame limit (28f3e1a, LTO-all,
  100%, zones off): statue ~17.2-18.1 fps (15.9 without), Gelato ~17.0
  (15.4), Delfino 18-23; no lag in the file select, nothing out of place.
  The game's thread is now the limit (Main ~93% busy, stages ~52-55 ms);
  AUTO stepping down to 87/75% gains nothing.

## Game thread budget (phase 1 of the 20-25 fps plan)
- Normal build (AUTO 75%, statue): main thread ~46-49 ms a frame, the sound
  thread's turns another 5-6.6 ms (x24): move 11, anim 6.6-7.2, last tick
  5-6, hits 1.7, gx list 9.4-12.4, gx post 12.7-14.4; inside them J3D draw
  8.8-11.6 (x40-43), J3D calc ~3, J3D view ~2, mat DL ~1.9.
- Profile (28f3e1a profiling build, DRAW THREAD on, 100%, statue; fibers
  off, so the 24% in switch_to is the sound thread's turns, JASystem's
  sequencer and DSP channel updates): GX API encoding ~14% of the samples
  (Put32/PutF32/Put8, apiBP/XF/CP, setField, pipeAppend, the shadows,
  maybeSubmit, __GDWrite), the paired-single matrix routines ~8.6%
  (inflated: the profiling build instruments inlined helpers), and
  inclusive: J3DDrawBuffer::draw 13.5%, TObjHitCheck::checkActorsHit 7.5%,
  TLightCommon::setLight 7.1% and ReInitializeGX 6.6% (setLight calls
  ReInitializeGX, ~140 GX calls, and SMS_DrawInit every time; also
  instrumentation-heavy), J3DModel::calc 6.9%, J3DModel::entry 6.5%.
- Candidates, largest first: the sound thread on another core (5-6 ms a
  frame; needs the emulated OS to run two threads at once: a big change),
  a cheaper GX hand-over (the encoding), ReInitializeGX/setLight (timed
  now), NEON matrices (below).
- NEON MATRICES (testing menu, live, on; SMS_VITA_NEON_MTX; mtx_neon.inc):
  PSMTXConcat, PSMTXCopy, PSMTXMultVec, J3D's indexed and array concats,
  J3DPSMulMtxVec and the weight envelope mix in NEON quad registers. The
  same products and sums in the same order (NEON's VMLA rounds the product,
  as the Vita's FMA = a * c + b), the implicit last row's "+ 0 * x" kept per
  lane: bit-identical to the scalar routines on 200000 random cases
  (scalar NEON model on x86; denormals aside, which NEON flushes).
- New perf stages "(GX reinit)" and "(set light)" (decomp patch
  zzzzzzzz-vita-9C): their time and calls per frame.
- NEON MATRICES test (05102e8, 100%, DRAW THREAD on, zones off): statue
  17.4-18.1 fps on, 17.4-18.2 off; Gelato 17.6-18.4 on, 17.4-18.3 off: no
  measurable change (the matrix routines are a small share in the normal
  build). It stays on (same results, bit for bit). Gelato is now ~18 (17.0
  in the run before).
- (GX reinit) 2.4-2.6 ms a frame in ~30 calls (~83 us each), (set light)
  2.8-3.0 ms in ~18 calls (it holds 18 of the 30 reinits): ~5% of the
  game's thread, sound turns inside them included. Now both are timed
  without the sound's turns when those are timed (SMS_GX_ZONES=1).
- PERF ZONES (testing menu, next start, off): sets SMS_GX_ZONES=1 for the
  run (the detailed timers), so env.txt needs no edit; the menu's saved
  choice wins over env.txt, as for the other items.
- Zones run (133a7ef, PERF ZONES on, statue ~15 fps with zones): objects
  per frame (own time, sound turns inside): TLightWithDBSetManager 6.7 (x6),
  JDrama::TDrawBufObj 6.5 (x45, J3D packet drawing), TMario 4.2,
  TGCConsole2 3.4 (the HUD), TBaseNPC 3.3 (x237), TItemManager 3.3,
  TMarioParticleManager 3.2, TMBindShadowManager 2.2, TMapObjWave 2.0,
  TMapObjManager 1.8, TAnimalBird 1.6 (x119), TCoin 1.5 (x879),
  TLightCommon 1.5, TMirrorActor 1.3, TIdxGroupObj 1.2, TResetFruit 1.1
  (x279), TMapObjTree 0.9 (x160), TSMSDrawInit 0.5 (x6, ~83 us each).
  (GX reinit) 2.6 ms (x30) and (set light) 3.2 ms (x18) without the sound's
  turns: ReInitializeGX really costs ~85 us a call. Render side: BP writes
  ~28000, CP ~27400, XF words ~48000 a frame. scratchpad tool: objres.py
  names the classes from the symbols file.
- GX REINIT CACHE (testing menu, live, on; SMS_GX_MEMO; GXPC_MemoRun in
  gx_api.cpp, decomp patch zzzzzzzz-vita-9D): in dual core, ReInitializeGX
  is recorded (the bytes it appends to the stream, the shadow words it
  writes or changes, with their values before and after); a later call
  whose shadow holds the same values in those words (XF memory aside: the
  API writes it, never reads it) appends the bytes and writes the words
  instead of running ~140 calls. Up to 8 recordings; every 64th hit runs it
  for real and compares (a difference turns the cache off, logged). Perf
  line "GX reinit cache per frame": copied / recorded / checked. Words that
  depend on the state before (GXSetCurrentMtx keeps the texture matrix
  indices of MATIDX_A) can make it miss; the line shows how often.
- First GX REINIT CACHE test (fe60c3d): worse. Only ~1/3 of the calls
  matched one of the 8 recordings (copied x9.8, recorded x20 a frame: the
  state left by the draws before differs every time), and each recording
  (a 9 KiB snapshot and diff) cost more than the calls: (GX reinit) 7.9 ms
  on, 2.5 off; statue 17.6 on / 17.9 off, Gelato 16.8 on / 17.7 off.
- Now (learnt once, no key): the block runs for real, then a dry run on a
  copy of the shadow with the register words, XF memory and the directly
  set fields inverted (its commands cut off the stream after). Bits equal in
  both runs are constants; bits that differ must equal the same bits of the
  word before the block (checked in both runs), as the API's
  read-modify-writes do. Each call then appends the bytes with those bits
  filled from the current shadow and writes the shadow words the same way
  (~3 KiB copied, a handful of patched values). A stream or word the model
  cannot describe leaves the block uncached (logged); every 64th call runs
  for real and compares the bytes and every shadow word with the
  prediction (a difference: cache off, logged). g_dcSubmits (gx_dualcore)
  tells a recording that the stream was handed over meanwhile.
- GX REINIT CACHE, learnt version (736dc51): every call copied (~29.5 a
  frame, nothing re-learnt, checks all equal, nothing drawn wrong):
  (GX reinit) 2.5 -> 0.9-1.0 ms, (set light) 2.9 -> 1.9-2.0. fps unchanged
  (statue ~17.4-18.0 either way, Gelato ~17.8-18.4 on, 17.4-18.6 off): the
  render thread is now ~100% busy (54-58 ms a frame) and the game's thread
  waits 4-7 ms a frame for it. Next limit: the render thread (GX parse,
  display list checks/replays, flush); then the game's thread again.

## Render thread (phase 6)
- LEAN DRAW RECORDS (testing menu, live, on; SMS_VITA_LEAN_RECORDS;
  gx_render.cpp splitSend): DRAW THREAD's record per batch (~1000 a frame,
  with the batch's vertices and indices: ~1 MiB a frame) is written straight
  into the GL thread's queue (sizes first, then glt::reserve), where it went
  through s_rec (a std::vector whose growth zero-filled every byte) and was
  then copied into the queue by postData. The BP blocks (1 KiB compared)
  and XF registers are compared only when g_drawStateGen moved since the
  last record (every BP/XF register write that changes a value bumps it,
  but the PE token, draw done and texture invalidate registers, which no
  draw reads; a later comparison sends them). In the profile splitWrite +
  postData were ~23% of the render thread's busy time.
- DRAW THREAD is now on by default (fresh installs; the saved menu choice
  still wins).
- LEAN DRAW RECORDS test (39ab548): no change (statue ~17.6-18.0 either
  way, render thread 55-57 ms both): the profile's share for the record
  building was inflated. Kept on (same results). The game's thread spends
  ~11.6 ms a frame in "(swap)" (vglSwapBuffers, waiting for the GPU or the
  drawing thread) and ~6-8 ms waiting for the render thread; no CPU thread
  is at 100% (Main ~88%, others 30-66%): the GPU at 100% resolution may be
  the limit now. Next test: 75% against 100%.
- Save state hang (user, 736dc51 + DRAW THREAD: the Vita froze, home button
  music but no picture, log lost). Cause found: with DRAW THREAD, the game's
  thread took save state pictures (GXPC_ReadXFB) by calling flushBatch and
  splitSync itself, while the render thread was running (they are the
  render thread's), and the forwarded call on the GL thread ran dcSync,
  waiting for the render thread, which can be waiting for the GL thread (one
  frame ahead): a deadlock. Now every DRAW THREAD wrapper called from
  another thread than the render thread runs dcSync first (splitFrontEnter),
  and the bodies run on the GL thread skip dcSync (dcSyncHere). And
  onRenderThread() (gx_dualcore) compares sceKernelGetThreadId with the
  render thread's id: pthread_equal never matched on the Vita, so dcSync
  never returned early there, and render-thread host ops that call
  recordLayoutOp (the HUD's layout setters) or GXPC_InvalidateRange took
  the game thread's path (recorded the call into the game's stream again).
  With the fix the HUD layout ops take effect on the render thread.
- Cheats (cheat menu, off by default; decomp patch zzzzzzzz-vita-9E):
  INFINITE AIR (mAir kept at mMaxAir, in thinkWaterSurface), 99 COINS (gold
  coin flag 0x40002 brought up to 99 each frame while on; the 100th coin
  gives the shine as usual), FREEZE TIMERS (the director's stopwatch unkE8,
  which the HUD's countdown/stopwatch and the scripts' getRestTime read, is
  kept stopped while on; started again when the cheat goes off if the
  cheat stopped it).
- Resolution test (d83dd83; save states saved and loaded fine, INFINITE AIR
  and 99 COINS work): statue 100% ~17.7 fps with ~11.5 ms a frame waiting
  in the swap (the GPU), render thread 55 ms; 75% 20.4-20.9, 50% 19.8-20.5,
  swap ~0.2, game's thread 99% busy (~48 ms of stages). Gelato: 100%, 75%,
  50% all ~17.2-18.4, swap ~0.2 even at 100%, render thread ~75-80%: the
  game's thread (~55 ms of stages) is the limit there.
- Gelato's objects (zones run 9a121955): TMarioParticleManager 7.2 ms (3.2
  at the statue), TLightWithDBSetManager 6.8, TDrawBufObj 6.5, TMario 4.2,
  TBaseNPC 2.8 (x107), TSandBomb 2.5 (x40), TMapWireManager 2.4,
  TItemManager 2.2, TBossHanachan 2.0, TMapObjWave 2.0, TMirrorActor 1.6,
  TIdxGroupObj 1.5, TCoin 1.4 (x739).
- RESOLUTION AUTO rewritten (vita_perf.cpp autores_thread): it reads the
  frames' wait in the swap (g_swapTotal, stage 12) instead of the GPU timer
  (which no longer runs for it): down a step (100/87/75) when over 4 ms a
  frame in two 2 s readings, up when under 1 ms for a cooldown (8 s,
  doubled up to 64 s when a step up came back down within 6 s, reset when
  one held 30 s).
- AUTO test (84e5b8f): it stepped up and down every 10-40 s (the cooldown
  went back to 8 s 30 s after any step up, even one that came back down).
  Statue at 75% ~20 fps. Now: a step up that comes back down within 12 s
  doubles the wait (15 s at first, up to 128 s) and only a step up that
  holds 30 s resets it; up only after the wait stayed under 0.5 ms.
- Profile at Gelato (5310960 profiling build, ~2.8 fps with the
  instrumentation): game thread inclusive: TMarioParticleManager 23.4%
  (JPAEmitterManager::calc 11.3%, draw 11.2%, JPADraw::drawParticle 8.7%:
  every particle a GXBegin quad of 4 x (GXPosition3f32 + GXTexCoord2f32)
  plus per-particle colour/texture matrix calls), TConductor 21.3%,
  hit checks 7.7%, J3D packet drawing 11.9%; the sound's turns 20%.
- Pipe writers (gx_pc.h): GXPC_Put16/Put32 byte-swap once and store once
  (they stored byte by byte); GXPC_PutWords writes n words with one room
  check (apiXF's data, GXPosition3f32/2f32, GXNormal3f32, GXTexCoord2f32,
  GXParam3f32); GXColor4u8 one word. Same bytes (host test).
- Pipe writers test (5fbaf2c, 100%): statue ~17.4-18.0 (GPU-bound there:
  ~11 ms a frame in the swap), Gelato 18.2-19.3 (17.2-18.4 before): ~+1 fps
  where the game's thread is the limit.
- AUTO test (5310960): the statue settles at 87% (~20.5-21 fps; tries of
  100% came back down and the wait doubled 15 -> 30 -> 60 s), Gelato at
  75-87% ~20 fps (game thread 98-99%); Delfino on the way 25-30.
- Particle timers (decomp patch zzzzzzzz-vita-9F, perf stages 23-26):
  "(particle calc)" and "(particle draw)" (JPAEmitterManager::calcBase and
  drawBase, without the sound's turns) and counts "(emitters drawn)",
  "(particles drawn)" (sms_vita_prof_count).
- Particle timers (c82650e, AUTO): statue: calc ~0.9, draw ~1.0 ms, ~18
  emitters, ~145 particles; Gelato: calc ~2.7-3.2, draw ~3.0-3.7 ms, ~120-160
  emitters drawn for only ~230-310 particles: most of the cost is per
  emitter (~20 us of GX set-up each), many have no particle.
- SKIP EMPTY EMITTERS (testing menu, live, on; SMS_VITA_SKIP_EMPTY_EMITTERS;
  decomp patch 9F): JPAEmitterManager::drawBase skips emitters with no
  particle (getParticleNumber counts children too). Their draw only set GX
  state and ran the emitter draw callback (the game's are empty).
- Goop gone in Bianco Hills (user; 5fbaf2c and c82650e, both with
  RESOLUTION AUTO, which changed the scale several times in the level).
  Suspect: the scale changes (texture copies made again at the new size,
  the EFB made again). Copies made again are now logged ("texture copy ...
  made again"); test: Bianco at a fixed 100% against AUTO.
- SHOW FPS smaller (2 px units) with "FPS" after the number; SHOW
  RESOLUTION (testing menu, on) shows the internal resolution top right.
- Goop gone on any resolution change (user: 100 -> 86% by hand too). Cause:
  copyEfb re-specified the goop's copy texture at the new size in place
  (glTexImage2D on the same name); the goop's texture now points at
  nothing valid. Now a copy that changes size gets a new texture name (the
  old one deleted through efbCopyRegister, vitaGL defers the delete).
- Crashes sms_1, sms_4 (abort in std::bad_alloc, heap at 135-164 MB of the
  192 MB): a save state built the whole MEM1+ARAM image and its compressed
  copy (+40 MB at the peak) and a load needed 40 MB in one piece. Now the
  save compresses block by block straight into the file
  (state_file write_file_streaming, BigChunk for MEM1/ARAM) and the load
  checks the chunks (chunk_check: one block of scratch) and decompresses
  straight into MEM1 and ARAM.
- Crashes sms_2, sms_3: GPU crashes in very heavy scenes (270-290k
  vertices a frame, grass): the parameter buffer (GPU BUFFERS x1, 16 MiB)
  or LEAN DEPTH are the suspects; test GPU BUFFERS x2, then LEAN DEPTH off.
- Cheats (decomp patch zzzzzzzz-vita-A0): INFINITE WATER no longer makes
  the rocket's trigger endless (rocketing() lifted Mario for as long as it
  was ACTIVE); FREEZE TIMERS also holds coins on a countdown (TCoin::perform,
  MAP_OBJ_FLAG_DISAPPEARING: the red coin switch's eight). New: GOD MODE
  (isInvincible), GRAB DURIANS (hitWantToTake, no kick freeze), ALL NOZZLES
  (changeBackup cycles Spray, Hover, Rocket, Turbo), FLUDD IN AIR
  (ROCKET_LANDING no longer locks the pump or rocketCheck), INFINITE YOSHI
  JUICE (TYoshi::unkC from unk8, the Yoshi nozzle's water from unkD4),
  INFINITE YOSHI FLUTTER (thinkHoldOut: state 2 back to 0 when let go).
- Test (866c46b): cheats all work; save state load in the crashing zone
  works; GPU BUFFERS x2: no crash in the grass zone (6 fps there); the goop
  still vanishes at a resolution change, so the new texture name was not
  it. Diagnostics: "goop copy" lines (the 8-bit copies to the goop maps,
  the first four after each resolution change, with what their texture
  held before: mean and texels not 0) and "goop map ... drawn from" lines
  (the texture each goop map is drawn from, when that changes).
- Goop diagnostics test (e1551b6): the goop slid away and vanished at a
  steady 87% (in the stage's opening film), no resolution change needed:
  a Bianco map (512x512 texels at 0x8397c360) went from mean 55 / 14 of 64
  texels set to 0 in ~650 frames. Cause: below 100% the map's copy was
  446x445 and read the EFB with linear filtering half a pixel off where the
  map had been drawn, and the map is drawn from its last copy and copied
  back every frame: a little shift and blur each frame. Fix: 8-bit colour
  copies are made at their size in texels, each texel the EFB pixel under
  its centre (nearest): one pass loses what the smaller EFB cannot hold,
  later passes give back the same map; no copy remade at a resolution
  change. GOOP READBACK off: the goop felt but not seen (expected: the
  game's checks then read the map in memory, never updated).
- Grass zone (stage 23?, GPU BUFFERS x2, no crash, ~6 fps): ~285k vertices
  and 450 texture uploads a frame; game thread "gx list" 63 ms, render
  thread 148-152 ms a frame (100% busy). To look at.
- Blue box in Delfino (by the log in the river): the game's square shadow
  volume (TMBindShadowManager::drawShadow, shadowCube.bmd, colour
  1E3273B4), the whole front of the box coloured instead of where it meets
  the ground. Trace (DRAW THREAD off) shows the GX state as the game sets
  it; not changed by SAME-STATE DRAWS, LEAN DRAW RECORDS, UNIFORM CACHE,
  DL REUSE, MAT DL REUSE, GX REINIT CACHE. Left for later (user: minor).
  (A trace taken with DRAW THREAD on prints the front end's state, not the
  draws': take traces with it off.)
- Grass zone (stage 23): TMapObjGrassManager draws ~95,000 blades a frame
  as immediate triangles (GXPosition3f32/s16 + GXColor1x8 per vertex):
  ~285k vertices, game thread "gx list" 63 ms, render thread ~150 ms.
  FAST GRASS (testing menu, live, on; decomp patch zzzzzzzz-vita-A1): each
  group's blades built once at load into display lists (PNMTXIDX, s16
  position, colour index), the camera-facing feet and the 10 swing offsets
  as position matrices (slots 0-1 feet, 2-9 swings; blades with swing 8-9
  in a second list): the port's DL cache keeps them decoded on the GPU.
  ~24 bytes a blade a distance (~4.6 MB for 95k blades).
- FAST GRASS test (e93379c): the grass zone at ~29-30 fps (75%), commands
  ~1970 -> ~230 KiB a frame, render thread 150 -> 11-35 ms; heap 101 ->
  121 MB there (the DL cache's decoded copies).
- Defaults now (user's choice): RESOLUTION AUTO, GPU BUFFERS x2, SHOW FPS
  and SHOW RESOLUTION off; the rest as they were. Saved menu choices
  (ux0:data/sms/cheats.txt) still win over them.
- Settings version (cheats.txt "settings_version=2"): the testing menu's
  saved choices are used only from a file of the current version, so an
  update's new defaults reach players who saved before it (cheats kept).
- Gelato Beach with the defaults (bd8d7da build, AUTO): 20-22 fps at 75,
  87 and 100% alike (the game's thread at 98-99%: ~49 ms a frame: move
  10, anim 7, last tick 6.6, gx list 11.4, gx post 11.6, of which J3D draw
  9.2, particles calc 2.9 + draw 3.4 with ~140 emitters for ~255
  particles); render thread 43 ms (87%). Resolution does not help there.
- UNBREAKABLE WATERMELONS cheat (decomp patch zzzzzzzz-vita-A2,
  port_cheat_strong_melons): TBigWatermelon::rebound no longer rots /
  bursts it, touchActor no longer bursts it falling onto something or on
  Mario; the water still bursts it (a new one grows).
- ANY FRUIT HATCHES YOSHI cheat (decomp patch zzzzzzzz-vita-A3,
  port_cheat_any_fruit): TEggYoshi::touchFruit accepts any fruit.
- KING BOO ALWAYS FRUIT cheat (decomp patch zzzzzzzz-vita-A4,
  port_cheat_boo_fruit): TTelesaSlot::forceStopSlot forces result 2 (fruit)
  on the stopped drum, the other drums are always forced to it, and
  getSlotResult answers 2.
- Defaults check (5e18af7 log): "settings saved before version 2" then
  AUTO, GPU buffers x2, fps/resolution shown 0; the user turned SHOW FPS and
  SHOW RESOLUTION on in the menu afterwards (saved since).
- Photo (11:53) of the testing menu: RESOLUTION 100%, SHOW FPS/RES on, and
  (user) GPU BUFFERS x1, after a session (log 86d74f36, build 5e18af7) that
  started at AUTO / x2 and changed only show_fps and show_res. Only
  vita_menu.cpp writes cheats.txt, and X steps a row (AUTO -> 100%, x2 ->
  x4 -> x1), so most likely rows were stepped while looking. Added RESET
  TO DEFAULTS (X) as the testing menu's last row: every testing item back
  to the values it had before the saved ones were read.
- Menu colours: a value is grey at its default, green when changed. The
  testing items' default was their first choice (ON for kOnFirst, 100% for
  RESOLUTION, x1 for GPU BUFFERS, ON for SHOW FPS...): now the value each
  had before the saved ones were read (g_testingDefaults); cheats keep
  their first choice (all OFF / x1).
- Hotel Delfino, electric goop (a0bcadd log): 12-16 fps at 100% and AUTO
  stayed at 100%: the game's thread ~50% (~30 ms of work), the render
  thread 100% (~70-80 ms a frame), the swap 0.1 ms. The waits were not in
  the swap, so AUTO saw nothing. Now the dual core line also prints the
  waits for the GL thread and for the GPU (GXPC_GlThreadWaitSeconds,
  GXPC_GpuWaitSeconds: pixel counts, copies read back, fences), and AUTO
  counts the GPU waits with the swap's.
- Electric goop sparks after cleaning: TPollutionLayer::getPollutedPosNear
  (electric(), spread()) read the goop map in memory, which the Vita never
  updates (no write-back): now through GXPC_GoopTexel (decomp patch
  zzzzzzzz-vita-A5), like isPolluted and cleaned.
- Hotel test (086fc3c): sparks fixed. Waits for the GPU 0, for the GL
  thread 30-40 ms a frame; 16-19 fps at 87%, 12-15 at 100% (AUTO went back
  up: the swap was quiet). The GPU's limit shows as the GL thread's waits
  there. AUTO now counts the waits for the GL thread too, and checks a step
  down taken for them: unless the fps rose 5% two readings (4 s) later it
  is undone and they are ignored for 60 s. Quiet (for a step up): swap
  < 0.5 ms and GL waits < 2 ms.
- Noki Bay GPU crash with GPU BUFFERS x2 (326bb31); no crash with x4 in the
  same place (64 MiB parameter buffer, ~107 MB of GPU memory still free).
  Default now x4, settings version 3 (the testing menu's saved choices
  give way to the defaults once more). Hotel with the new AUTO: 75%,
  19-21 fps (12-15 at 100% before).
- WATER DISSOLVES SEALS cheat (decomp patch zzzzzzzz-vita-A6,
  port_cheat_water_seals): TSeal (the orange seals, gene_orange) dies to
  any water, not only when gpModelWaterManager->unk5D5F (the juice colour)
  is set.
- Black screen after the final fight's film (f20f2e2 log, stage 52 then
  the film): no frame, no draws, the main thread ~10% CPU and handing over
  to one other game thread (entry 0x811970e1) ~880 times a second, for
  minutes: a wait that never ends while loading the last stage. Hang
  report added: after 10 s without a frame (then every 60 s) each game
  thread's entry, state and the Thumb return addresses on its stack
  (port_os_dump_threads, fiber mode), three samples 100 ms apart.
- Final fight (8124298 log): loaded (shader warm-up 7.5 s for stage 60);
  12-16 fps at 75% (AUTO's lowest), the render thread 100% busy, waits for
  the GL thread 23-50 ms a frame. "Strange water physics" in Bowser's bath:
  TBathWaterMeshRenderer makes the water's height map from a 24-bit depth
  copy (GX_TF_Z24X8, meshTexWidth^2 texels) that the CPU decodes
  (makeHeightMap) and getHeight uses; on the Vita depth copies read as the
  far plane and were never written back, so the heights were wrong. Now:
  vitaGL patch 0011 (vglTexImageDepthBufferFb: a framebuffer's linear DF32M
  depth buffer as a texture, rows of the width aligned to 32), the Vita copy
  shader encodes depth copies like the PC's, depth copies are made at their
  texel size, and are written back from the copy texture's memory (the
  frame before's copy, no GPU wait). AUTO gets a 62% step.
- Bath test (f9c1d95): steam fine, no water in the tub at all (the heights
  now read as 0?). Diagnostics: "depth copy" lines (the depth buffer's row
  width, the depth range read per copy); a copy that read nothing (all 0)
  is written back as the far plane, as before.
- Bath test (2570289): the depth buffer as a texture works (rows of 864 for
  854), but every depth read was 0..0x00FFE0: 65504, half precision's
  largest number (the shader compiler's fast maths): depth * 16777215
  stopped there, the high byte was always 0, so every height ~0 (no water
  in the tub; the water running out after each stone was the particles,
  fine). The shader now takes the 24 bits a byte at a time from the
  fraction left, no number above 256.
- Bath test (9946f39): water visible, but every depth read was 000000..ff0000:
  only the high byte, the depth sampled as a half (11 bits), so the heights
  moved in steps of 1/256: the duck and Bowser Jr's boat jumped, the water
  had vertical lines. The EFB copy program is now compiled without the fast
  maths and reads the depth with tex2D<float4> (a 32-bit float); if the
  compiler refuses that, the old program. The log says which
  ("EFB copy program: 32-bit / half precision depth reads").
- Freeze (build 1e344721, Delfino Plaza as the Gatekeeper appears, after
  ~2300 texture uploads): no frames, sound alive; the boot thread running
  (~94% of the time) and handing over ~440 times a second to the priority-2
  thread, which went straight back to waiting: a loop waiting for
  something that never came. The symbols sent were of another build, so
  the addresses could not be read. The hang report now also lists the
  running thread's return addresses from where it last switched out (a
  loop that yields keeps its callers' frames there).
- Freeze 2 (6a8f1a9, leaving Ricco Harbor in the closing wipe; freeze 1
  was in a wipe too, leaving Bianco Hills). Symbols with the load offset
  (log's sms_vita_prof_now minus the symbol file's: 0x21000 this run,
  0x9000 the first; the Vita loads the module at different addresses):
  the game thread is in TApplication::gameLoop -> TSMSFader::draw ->
  Hx_UpdateWipe -> GXDrawDone -> gx::dcSync, waiting (1 ms slices,
  yielding) for the render thread to finish its chunks; it never does.
  The audio thread just waits for the DSP, as usual. The render thread
  shows 0% busy, but its time is only counted when a chunk ends: it is
  most likely stuck inside one (waiting for the GL thread, which may be
  waiting for the GPU). The hang report now adds the render thread's
  queue (chunks in/done, running or idle) and the GL thread's state (the
  command it is running, queue position, who waits for it and for what).
- Freeze 3 (1fedfab, leaving a level again): the render thread is in a
  chunk, waiting for the GL thread "for an answer" (the frame-end flag:
  at most one frame ahead); the GL thread is inside a queued
  executeCopy (callThunk<executeCopy::lambda>), the same command for 15 s,
  with 785 KiB queued behind it. So the GL thread is stuck in the copy or
  present path. Not a resolution change (none near any freeze). The hang
  report now names the last place reached there (copyEfb's steps, the
  write-back's glReadPixels, fence and query waits, vglSwapBuffers, the
  frame's prefetches) and the copy's size, and the log says once if the
  GL thread ever waits for its own queue (which can never end).
- Freeze 4 (6ba3a6f): the GL thread was at "pixel count: wait for a
  query" (a 640x448 copy to the screen), for good. Cause, in our vitaGL
  patch 0008 (sms_wait_query): a query ended while no scene was open
  (right after a swap, before anything is drawn) gets sync = fence + 1;
  waiting for it, scene_reset() opens a scene but ends none (needs_end_
  scene is false after a swap), so the fence never reaches sync and the
  loop spins forever. The wipes leave the pixel count running (cleared,
  never read): a query per copy piles up, and at 32 pixMetricPause waits
  for them all; one from that gap froze the game. vitaGL patch 0012: if no
  scene was ended, the query waits for the scenes already ended (its
  samples can only be there).
- Logs lost on hard freezes (the PS button cannot leave the game; the
  Vita is switched off): sms.log is written unbuffered, but the memory
  card records a file's size only when it is closed. The perf thread now
  closes and reopens it (freopen) every 5 s and after each hang report,
  and runs at priority 70 (above the game's threads) so it still reports
  when they spin.
- Test (1370499): three GPU crashes in quiet places (Gelato, the Casino,
  Pianta Village; 60-180k vertices a frame, so not the buffers), none of
  them before the depth copies. Suspect: the EFB copy program (since
  1e344721 compiled without fast maths, so its branches may be flattened)
  reads u_depth on unit 1 in colour copies too, and on the Vita unit 1 then
  held s_efbDepth = 0 (no depth texture), i.e. whatever was bound there
  before: possibly a texture since freed, or the depth alias of an EFB
  since remade. Colour copies now bind a 1x1 texture on unit 1.
- COASTER LAPS cheat (decomp patch zzzzzzzz-vita-A7, cheat menu: 2, 4, 8,
  NO END): Pinna Park's coaster ride ends on the stage clock
  (CPolarSubCamera::drawJetCoasterBalloonMessage_, gpMarDirector->unk58:
  messages at 0x3C, 0x1DB, 0x1D4C, 0x3A98; lost at 0x57E4); the frames
  after the start's two are scaled by laps/2, or never reached.
- Pinna Park (sms_5): 20-30 fps mostly, at 62% (AUTO's step back up waits
  240 s after the last ones were undone).

## v1.2: the same picture for less work (January 2027)
Method: the port's Vita code runs on a PC (the sce* calls shimmed, vitaGL's
part played by a null GL or by a real one, the Cg programs turned into GLSL):
pictures of nine places compared pixel by pixel with v1.1's, and the same code
built for ARM run in qemu with a plugin that counts instructions and cache
misses per function and thread. With 1 cycle per instruction, 20 per L1 miss
and 110 per L2 miss its estimates match the Vita's measured times (statue:
game 54, render 47-58, GL 27 ms).

Estimates at Delfino's plaza (ms a frame), v1.1 -> now: game's thread 54 (62
with the mixer's share) -> ~40 and the movie's 5.7 on a thread of its own;
render thread 47 -> 24; GL thread 27 -> ~24 (without vitaGL).

- SHORT SHADERS (gx_shader_short.inc, gx_plan_vita.inc). Colours in 0..1, TEV
  stages folded, dead ones dropped, no dependent texture reads (the matrices
  hold the scale); a draw without matrix indices reads its own few rows
  (clip, view, normal, texture matrices multiplied on the CPU). planDraw
  follows the range of the alpha through the stages (textures' least and most
  alpha found at upload) and drops: alpha tests that always pass, blends by an
  alpha of 255, and, where the frame buffer's alpha is known (the game's own
  clears), draws that leave the alpha alone write the same value instead. The
  SGX removes hidden pixels only for draws without blend or test that write
  all four channels: in the plaza 42000 of the 127000 triangles became such
  (the scenery). Blends by an alpha of 0 are left out whole (TAfterEffect's
  blur at rest, a screen's worth).
- DRAW THREAD's records (gx_split_vita.inc): a bit per register written; the
  GL thread learns which kinds of state moved and sets up only those; programs
  are found by a hash of their registers kept up to date with each change.
- SKIP UNCHANGED (gx_api.cpp, Known): the API knows what the render thread's
  registers hold (its own writes, forgotten where a display list or a raw pipe
  write may have set others): in the plaza 12400 of 18200 BP writes a frame
  were of the same value. Checked in the simulation: billions of writes left
  out over eight levels, none wrong.
- Display lists: four places per set for the lists sent by address (with one,
  ~90 lists a frame pushed each other out: 190 KB copied twice), one compact
  entry per list (DlHot), state lists compiled to register tables (J3D's vertex
  lists write 24 array registers each, 590 times a frame).
- GX block cache: J3DSys::drawInit too (28 times a frame).
- The moving collision's grid is cleared where it was written; the particle
  manager skips effects nobody asked for (120 KB read a frame).
- The movie decoder on a host thread (platform/thp/thp_worker.cpp): its DCFlush
  calls delivered interrupts on the wrong thread at first (DCStore now).

### v1.2 test 2
The game's thread in the plaza, same estimate: 44 -> 39 ms (prefetches are not in the model).
- J3DShape::draw (patch AC): a group's matrices and its list written into the
  stream in one go (GXPC_ShapeGroup); ~2800 matrices a frame went through six
  calls each. calcNrmMtx in one loop.
- GX block cache: constant registers compared four at a time (Memo::Row); the
  shadow words are written only with their register. Registers J3D writes by
  hand (GXPC_RawCP) do not reach the shadow, so CP and XF words always are.
- TMapObjWave::draw (AD): the height is a sum of one sine per column and one
  per row; the plaza worked out ~2800 sines a frame for it.
- Text (AD): a letter is one write; vertex format and font page once a line
  (the plaza's news ticker: ~450 letters a frame).
- Actor pairs (AE): told apart by their flags first.
- Lists in the program's own data (shadow volumes) are compared with the last
  call's bytes instead of sent whole.
- BACKGROUND SHADERS: vitaGL patch 0013 (vglPrecompileShader) makes cache files
  from any thread; the GL's own compiles wait at most for one, lending it their
  priority.
- Left: J3DModel::viewCalc's matrices on another core (~2-3 ms), the sequencer.

### v1.2 test 3
- SKIP OFF-SCREEN: each display list kept decoded has the box of its
  positions; the render thread leaves out one wholly past an edge of the
  scissor (CullEdges: planes through the eye; widescreen's shifts allowed for)
  before batching. J3DMatPacket::draw asks the same on the game's thread for
  shapes of one matrix that were off last time (the others every 8th frame:
  asking for all cost more than it saved). Plaza: 148 pieces, 17000 vertices a
  frame; Gelato 27000. 955 -> 808 draws.
- BATCH SHADOWS: a shadow is four draws (clear the alpha in its box, mark the
  volume's front, shade and clear at its back, clear the box). Groups apart on
  the screen cannot see each other's alpha: a level of such groups shares each
  pass; the last clear is once for all. Those off the screen are left out.
  Writing the volumes' vertices out to draw a pass in one call was slower (122
  to 294 vertices a volume).
- MATRIX THREAD (port_jobs): a ring of jobs, one worker on core 3 (else 1-2);
  whoever waits runs what nobody has begun. J3DModel's accessors wait for that
  model; the shapes' drawing, the frame's end and the stage's end for all.
- The stage's end waits for the drawing threads (GXPC_FinishAll): found by the
  tour in the simulation (a copy's write-back landed in back_nozzle_item.bmd).
- STUDY TOUR: port_tour.cpp over the warp menu's list. All 58 stops pass in
  the simulation with 20 and with 110 shines, no register skipped wrongly;
  pictures with SKIP OFF-SCREEN on and off are the same over Bianco Hills.
- Game's thread in the plaza, same estimate: 39 -> ~37 ms with the matrices on
  their core; render thread 24 -> 22; GL thread 27 -> 25.

### v1.2 test 4: the GPU
Pixels drawn a frame, in screens (a real GL in the simulation, GL_SAMPLES_PASSED per draw). "Blended" is what the SGX cannot skip: blends, and
writes of the alpha or the colour alone.

| | Test 3: blended | Test 4: blended |
| --- | --- | --- |
| Delfino Plaza (20 Shines) | 9.4 and 3 fills | 1.3 and 0.8 fills |
| Gelato Beach | 2.7 and 2 fills | 0.4 and 1 fill |
| Bianco Hills | 2.6 and 2 fills | 0.4 and 1 fill |

Pictures of both against test 3's: the same but for 2 in 255 at most (plaza), 4 pixels (Gelato) and none (Bianco, Noki Bay, the last fight).

- SKIP WATER PASSES (decomp patches AK, AM). TModelWaterManager::drawShineShadowVolume: 7 screens a frame in the plaza until 60 Shines. It
  counts in the alpha how many of five nested spheres round the Shine Gate each pixel is inside of, and darkens what is outside. With the
  camera inside the smallest (tested against its faces), the pixels beyond a sphere are those its far side does not hide: each sphere
  darkens only those. The boxes of water volumes, silhouettes and mirrors are not drawn when no drop marked anything. The bath's glow was
  max(0, picture - blur) + blur: one pass with the maximum (blend mode 4, the port's own).
- SKY LAST (AL): TPerformList holds back "DrawBuf Sky Opa/Xlu" until "DrawBuf MapOpa" is done, with the viewport's depth at the far plane.
  Some skies (Bianco) do not test depth: applyGlState makes them, by that viewport.
- CLEAN FILLS: the alpha's known value and dirty box (planDraw) leave out SMS_FillScreenAlpha or cut it. Boxes of what writes alpha come
  from the vertices, or from the box of a kept display list.
- The pixel counter: the game clears it, reads it and leaves it counting. It ran over the whole frame, and nothing could be left out then.
  It stops at the token that reads it.
- DIRECT SCREEN: the display copy swaps the frame buffer's texture with the one shown two frames before. The clear waits for the screen's
  scene: before, the frame buffer's scene was begun for it, stored, and loaded again.
- SMALL PASSES (vitaGL patch 0014, sceGxmBeginScene's valid region): goop maps, shadow pictures and the shirt's signs are drawn in the
  frame buffer's corner and copied out with a clear, 1 to 3 a frame, and each was a pass over 854 x 528 pixels with its depth, loaded and
  stored. The clear between frames is made corner first too (efbTouch). NOT testable in the simulation beyond the clears.
- COPIES ON DEMAND: a copy unread for 30 frames is left out, and made at the first draw that reads it (lateCopy).
- SHARED VERTICES (arenaUpload): the scenery is strips of 4 triangles, 1.5 vertices a triangle and no two alike for the GPU. Merging equal ones
  and ordering solid lists (tipsify, 16 entries) leaves about 1.05. At most 5 ms a frame are spent on it; the rest waits.
- The arena's leak: a list deformed every frame and drawn twice in it was uploaded each time (8.6 KB a frame): full after 2900 frames, then
  everything again. A list goes to the arena once it outlives its frame.
- JOIN PARTICLES: JParticle's quads (a position and a coordinate, no lit channel) take the TEV registers C0 and C1 in their vertices (VF_VREG,
  SHORT_VREG). Last fight: 29 draws became 1, the same picture to the bit.
- TRIM PARTICLES: the octagon round a texture's texels that are not see-through; quads over 2000 pixels are cut to it when a see-through texel
  comes to an alpha of 0. Textures keep 47 to 92%.

### v1.2 test 5: what is said twice
From a log of test 2 at 100%: with 126 draws (the file select) the GPU is what the frame waits for, 45 ms of 56; with 850 (at 75%) the
game's thread is, 38 of 38. So both count. Times below are estimates of the simulation's ARM build in Delfino Plaza (instructions and
cache misses): good for comparing, not for frame rates, and its memory is slower at writing what the GPU reads than the Vita's.

- SHORT COMMANDS (gx_api.cpp, decomp patches AO, AQ; game thread about -4 ms of 38, render thread +1):
  - A GX block (ReInitializeGX, J3DSys::drawInit; 55 a frame) goes as its address; the render thread compares it with the registers it holds,
    four at a time (memoApplyOp). The game's thread only notes that they are known now.
  - A shape's matrices (2800 a frame, 250 KB) go as the address of the model's array. J3D swaps two arrays, so the one being drawn is not
    written for a frame: GXPC_MtxWrite is called at the swap, and if the render thread has yet to read that array, waits for that frame, as the
    end of the frame would. One named twice in a frame is copied from then on. VSIM_BYNAME=1 sums the matrices when named and when read:
    none differ, also with the render thread slowed down.
  - A material's list the same way (J3DDrawPacket::beginDL).
  - Lists sent whole because something beside them was written (the stamps are of pages): 133 a frame, 49 KB. Compared with a copy: 4 left.
- JOIN PIECES (bakePiece, bakeVerts): Delfino's palms are 11 leaves of 36 triangles each, a list and a matrix per leaf, 154 draws in a row
  apart only by the matrix. A piece of under 5 KB, whose matrix does nothing but place it (no lit coordinates, perspective), is kept as
  pointers to its vertices (without doubles) and its matrices; the drawing thread writes them in the camera's coordinates straight into the
  vertex buffer, and the batch is drawn with the identity. Draws: plaza 698 -> 536, last fight 482 -> 290 (the bath's depth map was 161).
  A piece nobody joined goes the usual way until the next multiple of 64 frames. Transforming on the render thread instead cost more than
  it saved: three copies.
- The vectors of a display list made again are freed by the drawing thread after the batches that may read them. Before, they could be
  freed under it.
- TEXTURE ORDER (stageSend; vitaGL patch 0015, vglTexSwizzled): every level in Morton order, in one go (no glGenerateMipmap and no wait for the
  transfer queue). Two bytes a texel (U1U5U5U5) when every texel is exactly that, or for CMPR with see-through texels (565 colours: at most 4 in
  255 off); DXT5 for those where no such block uses the colour half way, exact. A texture uploaded more than 8 times goes line by line.
  Pictures: at most 4 in 255 on distant walls.
- Calls into vitaGL that have no proxy must check glt::onGlThread: the first font was uploaded before the draws moved to the drawing thread,
  and came out white in the simulation. SMALL PASSES (test 4) had the same hole in the first frames.
- The light round the Shine Gate from outside its spheres (AN): only the spheres the camera is outside of are counted in the alpha.
- Shadow volumes: 0.2 of the plaza's 4.6 screens, so a stencil would save 0.1. Left.
- STUDY TOUR compares: at the first slow view of each stop, windows of 2.5 s with everything on, without five of the options (the next five
  at the next stop) and with everything on again. `vita/tools/study_report.py` says how many ms a frame each saves, by stage.
