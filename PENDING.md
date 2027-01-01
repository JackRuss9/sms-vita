# Pending

Work on speed that is known and not done yet, by what it would relieve. What has been done, and how it was measured, is in
[NOTES.md](NOTES.md). The order depends on what a study tour of the console says (`vita/tools/study_report.py`).

## Measured on a console with v1.2 test 6 (a part of a tour)

- Gelato Beach, where one arrives, in first person: 23 fps at 100%. The game's thread is the limit (43.6 ms, 98% busy); the GPU is not waited for.
  Of it: moving 12.0, lists of the scene 10.5, the rest of the drawing 6.7, animation 5.2, the last step 6.3.
- Delfino Plaza, spraying: to be told apart by the whole tour.
- File menu, the page of the options: white points in the near sea (bottom right). The simulation draws it as the reference, so it is
  something only the console does. Suspects: TEXTURE ORDER (its two I4 textures with levels of their own) and the filter's precision.

## Waiting for a log of the console

- **Nothing of v1.2 has been measured on a Vita yet.** The estimates come from a simulation: picture comparisons, pixels drawn per frame
  and processor cost. First of all: a whole STUDY TOUR, and each new option on and off where the GPU is the limit.
- SMALL PASSES relies on `sceGxmBeginScene`'s valid region, which no simulation checks.
- Shader keys: programs the console compiles that the list does not have (`gx_shader_keys_short.inc`).

## GPU

| What | Where it would show | Notes |
| --- | --- | --- |
| The glow over the bath water | Last fight | One full-screen square of four texture reads, every pixel blended (`draw_mist`), and some two screens of alpha before it. Half size would show |
| Shader programs' cost | Everywhere | With about 4.5 screens a frame in the plaza, what each pixel costs matters more than how many there are. Needs the GPU timer with one kind of draw left out at a time |
| Transparent models' vertices | Water, characters | SHARED VERTICES only reorders solid draws |
| Vertex size | Everywhere | Normals of 12 bytes could be 4; a few hundred KB a frame, so little |
| Smoke and clouds at half size | Last fight | Only if it cannot be seen. Wind Waker gained 5 fps in a storm |

Not worth it, measured: shadows with the stencil (they are 0.2 screens of 4.6).

## Render and drawing threads

- **Materials drawn natively**, and **GXM without vitaGL** for the scene's draws. About 13 us a draw go in vitaGL; JOIN PIECES and JOIN
  PARTICLES take draws away instead. PACKET REPLAY tried keeping materials inside the GX layer and was slower on the console.
- Skinned models' matrices are copied four times on their way to the GPU (190 KB a frame).

Not worth it, measured: particles with moving textures (none in a row in nine places), the 2D screens' squares (40 draws, each with
a texture of its own: it would take an atlas).

## Game thread

- **DRAW OVERLAP**, as in Wind Waker: the lists of one picture drawn while the actors of the next one move. About 60% of this thread is
  drawing, so it is the largest gain possible and the one most likely to break something. It needs a core of its own: the fourth one
  (CapUnlocker), as the other two have some 10 ms left each. Worth it only if the console says this thread is still the limit.
- **A profile recorded on the console** (GCC's `-fprofile-use`, as in Wind Waker). One sampled in the simulation made the code slower (below).
- The sound's sequencer on another core (about 2 ms). The game calls into it from everywhere counting on it not running meanwhile (one
  core, and the sound's thread never interrupted), so it would need a lock at every one of those calls.
- Actors far away or hidden: animation and collision less often. It must not change how the game plays.

## Ideas tried and left off

- PACKET REPLAY: 17 → 14.9 fps at the statue.
- BILINEAR MIPS, FAST SHADING HALF: no gain.
- Shadow volumes written out to draw a pass in one call: slower than their display lists.
- A profile sampled in the simulation (AutoFDO, seven places): 3-7% more instructions, and unrolled loops that crash on addresses not
  aligned to 8.
