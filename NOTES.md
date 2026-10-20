# Working notes (state of the port)

Where the Vita port stands and what is being chased, so work can pick up
from here in a new session.

## Works
- Boots from the disc image to the title, file select and the airport
  stage; controls; saves (ux0:data/sms/save).
- Renderer on vitaGL (Cg shaders generated in
  sms-port/platform/gx/src/gx_shader_vita.inc; first-time shader compiles
  are cached in ux0:data/sms/shader_cache).
- Skinned characters: transformed on the CPU (gx_render.cpp vitaCpuSkin).
  The GPU did not receive each vertex's matrix index attribute (it read 0);
  SMS_VITA_GPU_SKIN=1 or debug view 1 shows the GPU path.
- Shadows (GXSetDstAlpha): written by the fragment shader as a uniform
  (u_dstalpha), since the Vita has no constant blend factor (vitaGL rejects
  GL_CONSTANT_ALPHA and keeps the previous blend state).
- Audio is mixed (DSP HLE on its own thread) but not output yet.

## Open problems
1. Airport heat haze (being tested): the projected texture coordinates'
   divisor (third component of a 3-component TEXCOORD varying) reached the
   fragment shader wrong (the result radiated from the screen centre, the
   indirect offsets were ruled out with debug view 3). Texture coordinate
   varyings are now float4 (gx_shader_vita.inc): no change on the Vita.
   Current suspect: a vertex shader's computed index into the XF array
   (uniform float4 xf[200] : BUFFER[0]) reads the wrong row unless it is 0
   (skinning and texture matrix 33 both broke, index 0 works). With
   SMS_VITA_SHADER_PROBE=1 the log's "index probe" lines show which row the
   GPU reads for indices 0,1,5,33 (buffer vs default uniform array, uniform
   vs attribute index). First run: every case read 0, so the probe now has
   controls (a constant, the index values themselves, literal indices).
2. The talk balloon above Peach should show a "B"; it is missing.
3. Performance: ~10 fps at the airport, ~18 at the file select. EFB copies
   take ~30% of GPU-side time, "unk3C" ~25 ms; draws ~20%.
4. No sound output (sceAudioOut), movies skipped (SMS_SKIP_MOVIES=1),
   copy write-backs off, EFB peeks stubbed (sun flare).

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
