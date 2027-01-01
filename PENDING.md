# Pending

Work on speed that is known and not done yet, by what it would relieve. What has been done, and how it was measured, is in
[NOTES.md](NOTES.md). The order depends on what a study tour of the console says (`vita/tools/study_report.py`).

## Waiting for a log of the console

- **Nothing of v1.2 has been measured on a Vita yet.** The estimates come from a simulation: picture comparisons, pixels drawn per frame
  and processor cost. First of all: a whole STUDY TOUR, and each new option on and off where the GPU is the limit.
- SMALL PASSES relies on `sceGxmBeginScene`'s valid region, which no simulation checks.
- Shader keys: programs the console compiles that the list does not have (`gx_shader_keys_short.inc`).

## GPU

| What | Where it would show | Notes |
| --- | --- | --- |
| The glow over the bath water | Last fight | One full-screen square of four texture reads, every pixel blended (`draw_mist`). It could be made at half size, or read twice with the filter's help |
| The light round the Shine Gate seen from outside it | Delfino Plaza, early in the game | WATER PASSES handles the camera inside the light. Outside, the five spheres are still counted in the alpha: a stencil would do |
| Shadows with the stencil | Everywhere with characters | As in Wind Waker: no clearing of the alpha, no program for the marks. Needs a depth buffer with stencil in vitaGL |
| Textures in the GPU's own order | Skies, water, fences | vitaGL keeps textures that are not DXT1 line by line. In swizzled order the texture cache works better |
| CMPR textures with see-through texels | Trees, fences | Still four bytes a texel: DXT1 makes their see-through texels black, which shows at the edges |
| Transparent models' vertices | Water, characters | SHARED VERTICES only reorders solid draws. Blended ones known to be opaque could be too |
| Vertex size | Everywhere | Normals of 12 bytes could be 4 |
| The mirror's sky after its scene | Hotels, Pianta Village | SKY LAST only handles the main picture |
| Smoke and clouds at half size | Last fight | Only if it cannot be seen. Wind Waker gained 5 fps in a storm |

## Render and drawing threads

- **Materials drawn natively.** J3D's materials compiled once into the state the GPU needs, and the game sending "this shape, this
  material, these matrices". The largest piece left, and the riskiest. PACKET REPLAY tried something like it inside the GX layer and was
  slower on the console, so it would have to leave GX's registers behind.
- **GXM without vitaGL** for the scene's draws: about 8 ms a frame of the drawing thread in heavy places.
- Particles whose texture moves load a matrix each, and still are a draw each (JOIN PARTICLES): the matrix could go into the corners.
- The 2D screens' squares as one draw per texture.

## Game thread

- **DRAW OVERLAP**, as in Wind Waker: the lists of one picture drawn while the actors of the next one move. The largest gain possible on
  this thread and the one most likely to break something: it needs copies of the matrices and of `j3dSys`.
- **A profile recorded on the console** (GCC's `-fprofile-use`, as in Wind Waker). One sampled in the simulation made the code slower (below).
- The sound's sequencer on another core (about 2 ms).
- JParticle's corners written in one go, as letters are.
- Actors far away or hidden: animation and collision less often. It must not change how the game plays.

## Ideas tried and left off

- PACKET REPLAY: 17 → 14.9 fps at the statue.
- BILINEAR MIPS, FAST SHADING HALF: no gain.
- Shadow volumes written out to draw a pass in one call: slower than their display lists.
- A profile sampled in the simulation (AutoFDO, seven places): 3-7% more instructions, and unrolled loops that crash on addresses not
  aligned to 8.
