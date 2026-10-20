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
- Audio is mixed (DSP HLE on its own thread) but not output yet.

## Open problems
1. FIXED (index probe): on the Vita, int() in a shader rounds to nearest
   (halves to even), so the generated int(x + 0.5) read row x+1 of the XF
   block for every index but 0: skinning, texture matrices (heat haze, the
   balloon's "B"). Now int(floor(x + 0.5)); confirmed on the Vita. Skinning
   is on the GPU again (SMS_VITA_CPU_SKIN=1 or debug view 1: on the CPU).
2. File select sea (white streaks): the trace (frame 495) shows the scene is
   right until draw 144, an ortho fan (8 vertices, centre (320,224)) that
   samples the previous frame's half-size copy (0x82e3fe60, RGB565) with
   colour = vertex colour * texture, alpha = vertex alpha (chan ctrl 0441,
   the listed vertices have alpha 0), blend SRC_ALPHA/INV_SRC_ALPHA. On the
   GC it barely shows; on the Vita it replaces the whole screen with the
   copy, i.e. it draws as if alpha were 255. The generated shaders look
   right (checked with the host harness), so suspect the blend state
   actually applied by vitaGL (the glc cache vs. vitaGL) or the vertex alpha
   reaching the GPU. Next: in traces, log every vertex's alpha and read the
   blend state back from vitaGL (glGetIntegerv GL_BLEND_SRC_ALPHA, ...).
3. Performance: ~10 fps at the airport, ~18 at the file select. EFB copies
   take ~30% of GPU-side time, "unk3C" ~25 ms; draws ~20%.
4. No sound output (sceAudioOut), movies skipped (SMS_SKIP_MOVIES=1),
   copy write-backs off, EFB peeks stubbed (sun flare).

## Options (env.txt)
- SMS_ASPECT=stretch: the 4:3 picture over the whole screen.
- SMS_WIDESCREEN=16:9: a wider view (untested on the Vita).
- Controls: Cross A, Circle B, Square X, Triangle Y.

## Debug tools on the Vita
- Rear touch pad: cycles debug views (squares top-left): 0 normal,
  1 GPU skinning, 2 CPU skin to a non-default row, 3 no indirect offsets.
- Front touch: traces the next frame to ux0:data/sms/gx_trace.txt, with
  pictures (gx_trace_*.ppm: copies, the EFB after draws sampling a copy, the
  final EFB; rows top first) and texture matrices.
- sms.log: perf every 5 s, skinned matrix index histograms.

## Building
WSL: ./build.sh (deps into deps/, sms-port patched from
patches/sms-port/0001-build-for-the-ps-vita.patch), VPK in build/sms.vpk.
To change sms-port: edit in sms-port/, then regenerate the patch:
  cd sms-port && git add -N decomp-patches/ platform/gx/src/gx_shader_vita.inc \
    && git diff > ../patches/sms-port/0001-build-for-the-ps-vita.patch && git reset -q
