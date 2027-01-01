// Two menus: cheats (D-pad Left + Circle) and settings (D-pad Right +
// Square), with everything most players never need to touch in its ADVANCED
// SETTINGS, in alphabetical order (some take effect at the next start). Circle
// goes back, or closes. Up/Down choose, Cross or Left/Right change. While one is
// open the game gets no input. The choices of both are kept in
// ux0:data/sms/cheats.txt (they override env.txt's lines).
//
// The cheats are the PC port's own (sms-port platform/misc/port_cheats.cpp,
// read by its decomp patches; moon jump is sms-vita's,
// decomp-patches/zzzzzzzz-vita-91). The menu is drawn into the screen right
// before the swap (vita_gl.cpp) as a few hundred scissored clears: a 5x7
// font, no textures or shaders.
#include <vitaGL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/ctrl.h>

extern "C" int port_cheat_god_mode, port_cheat_infinite_fludd, port_cheat_infinite_lives, port_cheat_moon_jump,
	port_cheat_jump_height, port_cheat_infinite_air, port_cheat_coins_99, port_cheat_freeze_timer,
	port_cheat_grab_durian, port_cheat_all_nozzles, port_cheat_air_fludd, port_cheat_yoshi_juice,
	port_cheat_yoshi_flutter, port_cheat_invincible, port_cheat_strong_melons, port_cheat_any_fruit, port_cheat_boo_fruit, port_cheat_water_seals,
	port_cheat_coaster_laps;
extern "C" int sms_vita_show_fps;
extern "C" int sms_vita_show_res;  // vita_gl.cpp
extern "C" void GXPC_SetScale(float scale);  // sms-port gx_render.cpp
extern "C" void GXPC_SetFrameOverlap(int on);  // sms-port gx_dualcore.cpp
extern "C" void port_vi_set_late_yield(double share);  // sms-port vi.cpp
extern "C" void GXPC_SetYieldInWaits(int on);  // sms-port gx_dualcore.cpp
extern "C" void GXPC_SetPreemptPoints(int on);  // sms-port gx_api.cpp
extern "C" void GXPC_SetPreemptGap(int us);     // sms-port gx_api.cpp
extern "C" void GXPC_SetDlReuse(int on);        // sms-port gx_api.cpp
extern "C" void GXPC_SetMatDlKeep(int on);      // sms-port gx_api.cpp
extern "C" void port_audio_set_lean_irq(int on);  // sms-port audio/ai.cpp
extern "C" void GXPC_SetGoopReadback(int on);     // sms-port gx_render.cpp
extern "C" void GXPC_SetUniformCache(int on);   // sms-port gx_render.cpp
extern "C" void GXPC_SetMemo(int on);           // sms-port gx_api.cpp
extern "C" void GXPC_SetSkipSame(int on);       // sms-port gx_api.cpp
extern "C" void GXPC_SetSameStateSkip(int on);  // sms-port gx_render.cpp
// Settings the menu also changes (vita_main.cpp reads them at start-up)
extern "C" int sms_vita_scale_pct = 0;  // internal resolution, percent (0: AUTO, the default)
extern "C" int sms_vita_autores = 0;     // RESOLUTION AUTO (0 in the menu): vita_perf.cpp picks it
extern "C" int sms_vita_dualcore = 1;     // takes effect at the next start
extern "C" int sms_vita_overlap = 1;      // dual core: frame overlap (the next frame computed while this one is drawn)
extern "C" int sms_vita_glthread = 0;     // vitaGL on a thread of its own, at the next start
extern "C" int sms_vita_fastshade = 1;    // simpler pixel shaders (2: in half precision), at the next start
extern "C" int sms_vita_late_yield = 0; 
extern "C" int sms_vita_widescreen = 1;   // 16:9 (0: 4:3), at the next start
extern "C" int sms_vita_heat_haze = 0;    // the heat-wave shimmer, at the next start
extern "C" int sms_vita_thread_layout = 1;  // 1: DSP mixer off core 0; 2: also game threads on core 0; 3: the game's other threads on core 2 (next start)
extern "C" int sms_vita_fibers = 1;  // the game's threads as fibers on one Vita thread (next start)
extern "C" int sms_vita_obj_irq = 1;  // an interrupt check after each object's perform (sound turns)
extern "C" int sms_vita_goop = 1;  // 8-bit EFB copies written back to RAM (the goop's pollution maps)
extern "C" int sms_vita_lean_irq = 1;  // the AI layer waits for the mixer's kick instead of re-polling (on since fibers and the faster mixer)
extern "C" int sms_vita_dl_reuse = 1;      // unchanged display lists sent by address
extern "C" int sms_vita_mat_dl = 1;        // J3D material lists rebuilt the same: the last one kept (needs DL REUSE; on by default)
extern "C" int sms_vita_uniform_cache = 1;  // uniform uploads with the same inputs skipped
extern "C" int sms_vita_same_state = 1;     // draws with the state of the one before skip its set-up
extern "C" int sms_mtx_neon;  // sms-port mtx.cpp: NEON matrix routines (live)
extern "C" int sms_vita_bg_shaders = 1;  // BACKGROUND SHADERS: every known program compiled ahead by a thread of low priority (next start)
extern "C" int port_tour_on;               // STUDY TOUR (sms-port port_tour.cpp)
extern "C" int port_shadow_batch;          // BATCH SHADOWS (sms-port gx_vert.cpp; live)
extern "C" int port_water_passes, port_sky_last;  // SKIP WATER PASSES, SKY LAST (the same)
// live too: CLEAN FILLS, DIRECT SCREEN, SHARED VERTICES, JOIN PARTICLES, SMALL TEXTURES, COPIES ON DEMAND, TRIM PARTICLES, SMALL PASSES, TEXTURE ORDER, SHORT COMMANDS, JOIN PIECES (sms-port platform/gx)
namespace gx { extern int s_alphaFills, s_directScreen, s_meshShare, s_joinParticles, s_smallTextures, s_lazyCopies, s_trimParticles, s_smallPasses, s_texOrder, s_shortCmds, s_joinPieces; }
extern "C" int sms_vita_matrix_thread = 1;  // MATRIX THREAD: models' matrices on another core (sms-port port_jobs.cpp; next start)
extern "C" int sms_vita_cull = 1;           // SKIP OFF-SCREEN: pieces outside the view are not drawn (live)
extern "C" void GXPC_SetCull(int on);
extern "C" int sms_vita_memo = 1;  // GX REINIT CACHE: ReInitializeGX's recorded results reused (live)
extern "C" int sms_vita_skip_same = 1;  // SKIP UNCHANGED: register writes of what is there already stay out of the stream (live)
extern "C" int sms_vita_short_shaders = 1;  // SHORT SHADERS: programs cut down to what the picture needs (next start)
extern "C" int sms_vita_movie_thread = 1;   // MOVIE THREAD: movies decoded on a thread of their own (next start)
extern "C" int sms_vita_core3 = 1;          // FOURTH CORE: the sound mixer and the movies there, with CapUnlocker (next start)
extern "C" int sms_vita_skip_empty_emitters = 1;  // SKIP EMPTY EMITTERS: particle emitters with none not drawn (live)
extern "C" int sms_vita_fast_grass = 1;  // FAST GRASS: grass from display lists built once (decomp-patches/zzzzzzzz-vita-A1)
extern "C" int sms_vita_touch_capture = 0;  // FRAME CAPTURE (FRONT TOUCH): a front tap traces the next frame (vita_pad.cpp)
extern "C" int sms_vita_zones = 0;  // PERF ZONES: SMS_GX_ZONES=1, the detailed timers (next start)
extern "C" int sms_vita_direct_draw = 1;  // vitaGL's bigger program caches, no index scans (vita_gl.cpp)
extern "C" int sms_vita_gpu_buffers = 4;  // GXM ring/parameter buffers x1, x2, x4 (next start)
extern "C" int sms_vita_bilinear_mips = 0;  // trilinear textures read one mip level (next start)
extern "C" int sms_vita_cmpr_dxt = 1;    // CMPR textures uploaded as DXT1 (next start)
extern "C" int sms_vita_gpu_test = 0;    // a diagnostic: 1 flat pixels, 2 no texture reads, 3 no alpha-test discard, 4 no texture copies (next start)
extern "C" int sms_vita_draw_thread = 1;  // the draws on the GL thread, core 2 (next start; turns GL THREAD on)
extern "C" int sms_vita_pkt_replay = 0;  // J3D material packets drawn again from a recording (next start)
extern "C" int sms_vita_lean_depth = 1;  // copies, the screen and post passes keep no depth between scenes (next start)
extern "C" int sms_vita_gpu_scenes = 8;   // scenes per frame per texture render target (next start)
extern "C" int sms_vita_sound_waits = 1;
extern "C" int sms_vita_preempt_gap = 0;  // GX calls check for interrupts at most once per this many microseconds
extern "C" int sms_vita_sound_preempt = 1;  // GX calls as interrupt check points (the sound's turns)  // dual core: game threads (sound) run while GXDrawDone waits  // a late frame's share for background threads, percent

namespace {

const char* const kFile = "ux0:data/sms/cheats.txt";

enum Shown { ON_OFF, TIMES, PERCENT, OFF_ON_HALF, ASPECT, NUMBER, LAPS, TOUR, OPENS /* another menu */ };
struct Item {
	const char* key;   // in cheats.txt
	const char* label;
	int* value;
	const int* choices;  // the values it steps through
	int count;
	Shown shown;
	void (*changed)(int);  // applies a change now (null: read where it is used)
};
// STUDY TOUR (sms-port port_tour.cpp), by world: not kept between starts
const int kTours[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
const char* const kTourNames[] = {"OFF", "ALL, 1 HOUR", "DELFINO PLAZA", "BIANCO HILLS", "RICCO HARBOR", "GELATO BEACH", "PINNA PARK", "SIRENA BEACH", "NOKI BAY", "PIANTA VILLAGE", "CORONA MOUNTAIN", "LAST FIGHT"};
void resetChanged(int on);  // RESET TO DEFAULTS (below kAdvanced)
int g_reset = 0, g_opens = 0;

void scaleChanged(int pct)
{
	sms_vita_autores = pct == 0;  // AUTO starts at 100% (vita_perf.cpp's controller moves it)
	GXPC_SetScale(pct ? float(pct) / 100.0f : 1.0f);
}
void cullChanged(int on) { GXPC_SetCull(on); }
void overlapChanged(int on) { GXPC_SetFrameOverlap(on); }
void lateYieldChanged(int pct) { port_vi_set_late_yield(pct / 100.0); }
void soundWaitsChanged(int on) { GXPC_SetYieldInWaits(on); }
void soundPreemptChanged(int on) { GXPC_SetPreemptPoints(on); }
void preemptGapChanged(int us) { GXPC_SetPreemptGap(us); }
void dlReuseChanged(int on) { GXPC_SetDlReuse(on); }
void matDlChanged(int on) { GXPC_SetMatDlKeep(on); }
void leanIrqChanged(int on) { port_audio_set_lean_irq(on); }
void goopChanged(int on) { GXPC_SetGoopReadback(on); }
void uniformCacheChanged(int on) { GXPC_SetUniformCache(on); }
void memoChanged(int on) { GXPC_SetMemo(on); }
void skipSameChanged(int on) { GXPC_SetSkipSame(on); }
void sameStateChanged(int on) { GXPC_SetSameStateSkip(on); }
const int kOnOff[] = {0, 1};
const int kHeights[] = {1, 2, 4, 6};
const int kLaps[] = {3, 4, 8, 0};  // COASTER LAPS: 3 the game's, 0 no end
const int kScales[] = {100, 87, 75, 62, 50, 0};  // 0: AUTO
const int kFastShading[] = {1, 0, 2};  // the first of each list is the default
const int kOnFirst[] = {1, 0};
const int kLateYield[] = {0, 10, 25};
const int kLayouts[] = {1, 0, 2, 3};
const int kGpuBuffers[] = {1, 2, 4};
const int kGpuScenes[] = {8, 4, 1};
const int kGpuTest[] = {0, 1, 2, 3, 4};
const int kPreemptGaps[] = {0, 250, 500, 1000, 2000};
const Item kCheats[] = {
	{"coins_99", "99 COINS", &port_cheat_coins_99, kOnOff, 2, ON_OFF, nullptr},
	{"all_nozzles", "ALL NOZZLES", &port_cheat_all_nozzles, kOnOff, 2, ON_OFF, nullptr},
	{"any_fruit", "ANY FRUIT HATCHES YOSHI", &port_cheat_any_fruit, kOnOff, 2, ON_OFF, nullptr},
	{"coaster_laps", "COASTER LAPS (PINNA)", &port_cheat_coaster_laps, kLaps, 4, LAPS, nullptr},
	{"air_fludd", "FLUDD IN AIR", &port_cheat_air_fludd, kOnOff, 2, ON_OFF, nullptr},
	{"freeze_timer", "FREEZE TIMERS", &port_cheat_freeze_timer, kOnOff, 2, ON_OFF, nullptr},
	{"god", "GOD MODE", &port_cheat_invincible, kOnOff, 2, ON_OFF, nullptr},
	{"grab_durian", "GRAB DURIANS", &port_cheat_grab_durian, kOnOff, 2, ON_OFF, nullptr},
	{"air", "INFINITE AIR", &port_cheat_infinite_air, kOnOff, 2, ON_OFF, nullptr},
	{"health", "INFINITE HEALTH", &port_cheat_god_mode, kOnOff, 2, ON_OFF, nullptr},
	{"lives", "INFINITE LIVES", &port_cheat_infinite_lives, kOnOff, 2, ON_OFF, nullptr},
	{"water", "INFINITE WATER", &port_cheat_infinite_fludd, kOnOff, 2, ON_OFF, nullptr},
	{"yoshi_flutter", "INFINITE YOSHI FLUTTER", &port_cheat_yoshi_flutter, kOnOff, 2, ON_OFF, nullptr},
	{"yoshi_juice", "INFINITE YOSHI JUICE", &port_cheat_yoshi_juice, kOnOff, 2, ON_OFF, nullptr},
	{"jump_height", "JUMP HEIGHT", &port_cheat_jump_height, kHeights, 4, TIMES, nullptr},
	{"boo_fruit", "KING BOO ALWAYS FRUIT", &port_cheat_boo_fruit, kOnOff, 2, ON_OFF, nullptr},
	{"moon_jump", "MOON JUMP (HOLD CROSS)", &port_cheat_moon_jump, kOnOff, 2, ON_OFF, nullptr},
	{"strong_melons", "UNBREAKABLE WATERMELONS", &port_cheat_strong_melons, kOnOff, 2, ON_OFF, nullptr},
	{"water_seals", "WATER DISSOLVES SEALS", &port_cheat_water_seals, kOnOff, 2, ON_OFF, nullptr},
};
const int kWide[] = {1, 0};
const Item kSettings[] = {
	{"show_fps", "SHOW FPS", &sms_vita_show_fps, kOnFirst, 2, ON_OFF, nullptr},
	{"show_res", "SHOW RESOLUTION", &sms_vita_show_res, kOnFirst, 2, ON_OFF, nullptr},
	{"resolution", "RESOLUTION", &sms_vita_scale_pct, kScales, 6, PERCENT, scaleChanged},
	{"widescreen", "SCREEN (NEXT START)", &sms_vita_widescreen, kWide, 2, ASPECT, nullptr},
	{"", "ADVANCED SETTINGS", &g_opens, kOnOff, 2, OPENS, nullptr},
	{"reset_defaults", "RESET TO DEFAULTS (X)", &g_reset, kOnOff, 2, ON_OFF, resetChanged},
};
const Item kAdvanced[] = {
	{"bg_shaders", "BACKGROUND SHADERS (NEXT START)", &sms_vita_bg_shaders, kOnFirst, 2, ON_OFF, nullptr},
	{"batch_shadows", "BATCH SHADOWS", &port_shadow_batch, kOnFirst, 2, ON_OFF, nullptr},
	{"bilinear_mips", "BILINEAR MIPS (NEXT START)", &sms_vita_bilinear_mips, kOnOff, 2, ON_OFF, nullptr},
	{"clean_fills", "CLEAN FILLS", &gx::s_alphaFills, kOnFirst, 2, ON_OFF, nullptr},
	{"cmpr_dxt", "CMPR AS DXT1 (NEXT START)", &sms_vita_cmpr_dxt, kOnFirst, 2, ON_OFF, nullptr},
	{"lazy_copies", "COPIES ON DEMAND", &gx::s_lazyCopies, kOnFirst, 2, ON_OFF, nullptr},
	{"direct_draw", "DIRECT DRAW", &sms_vita_direct_draw, kOnFirst, 2, ON_OFF, nullptr},
	{"direct_screen", "DIRECT SCREEN", &gx::s_directScreen, kOnFirst, 2, ON_OFF, nullptr},
	{"dl_reuse", "DL REUSE", &sms_vita_dl_reuse, kOnFirst, 2, ON_OFF, dlReuseChanged},
	{"draw_thread", "DRAW THREAD (NEXT START)", &sms_vita_draw_thread, kOnFirst, 2, ON_OFF, nullptr},
	{"dual_core", "DUAL CORE (NEXT START)", &sms_vita_dualcore, kOnFirst, 2, ON_OFF, nullptr},
	{"fast_grass", "FAST GRASS", &sms_vita_fast_grass, kOnFirst, 2, ON_OFF, nullptr},
	{"fast_shading", "FAST SHADING (NEXT START)", &sms_vita_fastshade, kFastShading, 3, OFF_ON_HALF, nullptr},
	{"fast_switch", "FAST THREAD SWITCH (NEXT START)", &sms_vita_fibers, kOnFirst, 2, ON_OFF, nullptr},
	{"core3", "FOURTH CORE (NEXT START)", &sms_vita_core3, kOnFirst, 2, ON_OFF, nullptr},
	{"touch_capture", "FRAME CAPTURE (FRONT TOUCH)", &sms_vita_touch_capture, kOnOff, 2, ON_OFF, nullptr},
	{"overlap", "FRAME OVERLAP", &sms_vita_overlap, kOnFirst, 2, ON_OFF, overlapChanged},
	{"gl_thread", "GL THREAD (NEXT START)", &sms_vita_glthread, kOnOff, 2, ON_OFF, nullptr},
	{"goop_readback", "GOOP READBACK", &sms_vita_goop, kOnFirst, 2, ON_OFF, goopChanged},
	{"gpu_buffers", "GPU BUFFERS (NEXT START)", &sms_vita_gpu_buffers, kGpuBuffers, 3, TIMES, nullptr},
	{"gpu_scenes", "GPU SCENES (NEXT START)", &sms_vita_gpu_scenes, kGpuScenes, 3, NUMBER, nullptr},
	{"gpu_test", "GPU TEST (NEXT START)", &sms_vita_gpu_test, kGpuTest, 5, NUMBER, nullptr},
	{"gx_memo", "GX REINIT CACHE", &sms_vita_memo, kOnFirst, 2, ON_OFF, memoChanged},
	{"heat_haze", "HEAT SHIMMER (NEXT START)", &sms_vita_heat_haze, kOnOff, 2, ON_OFF, nullptr},
	{"join_particles", "JOIN PARTICLES", &gx::s_joinParticles, kOnFirst, 2, ON_OFF, nullptr},
	{"join_pieces", "JOIN PIECES", &gx::s_joinPieces, kOnFirst, 2, ON_OFF, nullptr},
	{"late_yield", "LATE FRAME: BACKGROUND", &sms_vita_late_yield, kLateYield, 3, PERCENT, lateYieldChanged},
	{"lean_depth", "LEAN DEPTH (NEXT START)", &sms_vita_lean_depth, kOnFirst, 2, ON_OFF, nullptr},
	{"lean_irq", "LEAN IRQ CHECKS", &sms_vita_lean_irq, kOnFirst, 2, ON_OFF, leanIrqChanged},
	{"mat_dl_reuse", "MAT DL REUSE", &sms_vita_mat_dl, kOnFirst, 2, ON_OFF, matDlChanged},
	{"matrix_thread", "MATRIX THREAD (NEXT START)", &sms_vita_matrix_thread, kOnFirst, 2, ON_OFF, nullptr},
	{"movie_thread", "MOVIE THREAD (NEXT START)", &sms_vita_movie_thread, kOnFirst, 2, ON_OFF, nullptr},
	{"neon_mtx", "NEON MATRICES", &sms_mtx_neon, kOnFirst, 2, ON_OFF, nullptr},
	{"pkt_replay", "PACKET REPLAY (NEXT START)", &sms_vita_pkt_replay, kOnOff, 2, ON_OFF, nullptr},
	{"perf_zones", "PERF ZONES (NEXT START)", &sms_vita_zones, kOnOff, 2, ON_OFF, nullptr},
	{"same_state", "SAME-STATE DRAWS", &sms_vita_same_state, kOnFirst, 2, ON_OFF, sameStateChanged},
	{"shared_vertices", "SHARED VERTICES", &gx::s_meshShare, kOnFirst, 2, ON_OFF, nullptr},
	{"short_commands", "SHORT COMMANDS", &gx::s_shortCmds, kOnFirst, 2, ON_OFF, nullptr},
	{"short_shaders", "SHORT SHADERS (NEXT START)", &sms_vita_short_shaders, kOnFirst, 2, ON_OFF, nullptr},
	{"skip_empty_emitters", "SKIP EMPTY EMITTERS", &sms_vita_skip_empty_emitters, kOnFirst, 2, ON_OFF, nullptr},
	{"cull", "SKIP OFF-SCREEN", &sms_vita_cull, kOnFirst, 2, ON_OFF, cullChanged},
	{"skip_same", "SKIP UNCHANGED", &sms_vita_skip_same, kOnFirst, 2, ON_OFF, skipSameChanged},
	{"water_passes", "SKIP WATER PASSES", &port_water_passes, kOnFirst, 2, ON_OFF, nullptr},
	{"sky_last", "SKY LAST", &port_sky_last, kOnFirst, 2, ON_OFF, nullptr},
	{"small_passes", "SMALL PASSES", &gx::s_smallPasses, kOnFirst, 2, ON_OFF, nullptr},
	{"small_textures", "SMALL TEXTURES (NEXT START)", &gx::s_smallTextures, kOnFirst, 2, ON_OFF, nullptr},
	{"preempt_gap", "SOUND CHECK GAP (US)", &sms_vita_preempt_gap, kPreemptGaps, 5, NUMBER, preemptGapChanged},
	{"obj_irq", "SOUND CHECKS IN OBJECTS", &sms_vita_obj_irq, kOnFirst, 2, ON_OFF, nullptr},
	{"sound_waits", "SOUND IN DRAW WAITS", &sms_vita_sound_waits, kOnFirst, 2, ON_OFF, soundWaitsChanged},
	{"sound_preempt", "SOUND PREEMPTION", &sms_vita_sound_preempt, kOnFirst, 2, ON_OFF, soundPreemptChanged},
	{"study_tour", "STUDY TOUR (PLAYS ITSELF)", &port_tour_on, kTours, 12, TOUR, nullptr},
	{"texture_order", "TEXTURE ORDER (NEXT START)", &gx::s_texOrder, kOnFirst, 2, ON_OFF, nullptr},
	{"thread_layout", "THREAD LAYOUT (NEXT START)", &sms_vita_thread_layout, kLayouts, 4, NUMBER, nullptr},
	{"trim_particles", "TRIM PARTICLES", &gx::s_trimParticles, kOnFirst, 2, ON_OFF, nullptr},
	{"uniform_cache", "UNIFORM CACHE", &sms_vita_uniform_cache, kOnFirst, 2, ON_OFF, uniformCacheChanged},
};
const int kSettingsCount = int(sizeof kSettings / sizeof kSettings[0]), kAdvancedCount = int(sizeof kAdvanced / sizeof kAdvanced[0]);
int g_settingsDefaults[kSettingsCount], g_advancedDefaults[kAdvancedCount];  // the values before the saved ones (sms_vita_menu_load)

// RESET TO DEFAULTS: X puts every setting, the advanced ones too, back to its default (the
// "next start" ones take effect at the next start), then the row reads OFF again.
void resetItems(const Item* items, const int* defaults, int count)
{
	for (int i = 0; i < count; i++) {
		const Item& it = items[i];
		if (it.value == &g_reset || it.shown == OPENS)
			continue;
		*it.value = defaults[i];
		if (it.changed)
			it.changed(*it.value);
	}
}
void resetChanged(int on)
{
	if (!on)
		return;
	resetItems(kSettings, g_settingsDefaults, kSettingsCount);
	resetItems(kAdvanced, g_advancedDefaults, kAdvancedCount);
	g_reset = 0;
	fprintf(stderr, "[vita] settings reset to their defaults\n");
}
struct Menu {
	const char* title;
	const char* opened;  // for the log
	const Item* items;
	int count;
	int selected;
	int top;  // the first row shown (the list scrolls past kRowsShown)
	int* defaults;  // null: the cheats, whose default is their first choice
};
enum { CHEATS, SETTINGS, ADVANCED, MENUS };
Menu g_menus[MENUS] = {
	{"CHEATS", "cheat menu open", kCheats, int(sizeof kCheats / sizeof kCheats[0]), 0, 0, nullptr},
	{"SETTINGS", "settings menu open", kSettings, kSettingsCount, 0, 0, g_settingsDefaults},
	{"ADVANCED SETTINGS", "advanced settings open", kAdvanced, kAdvancedCount, 0, 0, g_advancedDefaults},
};

volatile int g_open = -1;  // the menu shown (-1: none)
uint32_t g_prev;
bool g_waitRelease;  // after closing: the buttons stay away from the game until let go

// The settings' saved choices are kept only from a file of this version
// or later: a version with new defaults raises it, so an update's defaults
// replace the choices saved before it (the cheats are always kept).
// 2: AUTO, GPU BUFFERS x2, SHOW FPS / SHOW RESOLUTION off.
// 3: GPU BUFFERS x4 (x2 still crashed the GPU in Noki Bay).
const int kSettingsVersion = 3;

void save()
{
	FILE* f = fopen(kFile, "w");
	if (!f)
		return;
	fprintf(f, "settings_version=%d\n", kSettingsVersion);
	for (const Menu& m : g_menus)
		for (int i = 0; i < m.count; i++)
			if (m.items[i].shown != OPENS)
				fprintf(f, "%s=%d\n", m.items[i].key, *m.items[i].value);
	fclose(f);
}

void step(const Item& it, int dir)
{
	int i = 0;
	while (i < it.count && it.choices[i] != *it.value)
		i++;
	if (i == it.count)
		i = 0;
	i = (i + dir + it.count) % it.count;
	*it.value = it.choices[i];
	fprintf(stderr, "[vita] menu: %s = %d\n", it.key, *it.value);
	if (it.changed)
		it.changed(*it.value);
	save();
}

// ---- drawing
struct Glyph {
	char c;
	uint8_t rows[7];
};
const Glyph kFont[] = {
	{' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
	{'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
	{'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
	{')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
	{'%', {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}},
	{'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
	{',', {0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08}},
	{'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
	{'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
	{'/', {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}},
	{'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
	{'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
	{'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
	{'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
	{'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
	{'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
	{'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
	{'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
	{'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
	{'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
	{':', {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}},
	{'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
	{'=', {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00}},
	{'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
	{'?', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}},
	{'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
	{'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
	{'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
	{'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
	{'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
	{'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
	{'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
	{'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
	{'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
	{'J', {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}},
	{'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
	{'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
	{'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
	{'N', {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},
	{'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
	{'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
	{'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
	{'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
	{'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
	{'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
	{'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
	{'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
	{'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
	{'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
	{'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
	{'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
};

const uint8_t* glyph(char c)
{
	if (c >= 'a' && c <= 'z')
		c = char(c - 'a' + 'A');
	for (const Glyph& g : kFont)
		if (g.c == c)
			return g.rows;
	return kFont[0].rows;  // space
}

const int kScale = 2, kCellW = 6 * kScale, kLineH = 10 * kScale;
const int kRowsShown = 18;  // rows on the screen at once (544 pixels high)

// The menu is drawn into a bitmap (only when what it shows changes) that the
// renderer puts on the screen as one textured quad (GXPC_DrawVitaPanel): as
// a few thousand scissored clears it cost the render thread ~100 ms a frame.
const int kBmpMax = 512;
uint32_t g_bmp[640 * kBmpMax];
int g_bmpW, g_bmpH, g_orgX, g_orgY;  // its size, and its top left on the screen
uint32_t g_color = 0xFFFFFFFF;

void rect(int x, int y, int w, int h)  // screen coordinates, y from the top
{
	x -= g_orgX;
	y -= g_orgY;
	const int x1 = x + w < g_bmpW ? x + w : g_bmpW, y1 = y + h < g_bmpH ? y + h : g_bmpH;
	for (int yy = y < 0 ? 0 : y; yy < y1; yy++)
		for (int xx = x < 0 ? 0 : x; xx < x1; xx++)
			g_bmp[yy * g_bmpW + xx] = g_color;
}

void text(int x, int y, const char* s)
{
	for (; *s; s++, x += kCellW) {
		const uint8_t* g = glyph(*s);
		for (int row = 0; row < 7; row++) {
			const uint8_t bits = g[row];
			for (int col = 0; col < 5;) {  // runs of lit pixels as one rectangle
				if (!(bits & (0x10 >> col))) {
					col++;
					continue;
				}
				int end = col;
				while (end < 5 && (bits & (0x10 >> end)))
					end++;
				rect(x + col * kScale, y + row * kScale, (end - col) * kScale, kScale);
				col = end;
			}
		}
	}
}

void color(float r, float g, float b, float a = 1.0f)  // RGBA bytes in memory order
{
	g_color = uint32_t(r * 255.0f + 0.5f) | uint32_t(g * 255.0f + 0.5f) << 8 | uint32_t(b * 255.0f + 0.5f) << 16 |
	          uint32_t(a * 255.0f + 0.5f) << 24;
}

} // namespace

// Called on every pad read with the Vita's buttons: true while the menu has
// them (the game then sees none).
extern "C" bool sms_vita_menu_pad(uint32_t buttons)
{
	const uint32_t pressed = buttons & ~g_prev;
	g_prev = buttons;
	if (g_open < 0) {
		if (g_waitRelease) {
			if (buttons & (SCE_CTRL_CIRCLE | SCE_CTRL_SQUARE | SCE_CTRL_LEFT | SCE_CTRL_RIGHT | SCE_CTRL_CROSS))
				return true;
			g_waitRelease = false;
		}
		int open = -1;
		if ((buttons & SCE_CTRL_LEFT) && (buttons & SCE_CTRL_CIRCLE) && (pressed & (SCE_CTRL_LEFT | SCE_CTRL_CIRCLE)))
			open = 0;
		else if ((buttons & SCE_CTRL_RIGHT) && (buttons & SCE_CTRL_SQUARE) &&
		         (pressed & (SCE_CTRL_RIGHT | SCE_CTRL_SQUARE)))
			open = 1;
		if (open < 0)
			return false;
		g_open = open;
		fprintf(stderr, "[vita] %s\n", g_menus[open].opened);
		// the buttons that opened it stay down: no change until let go
		g_prev = buttons;
		g_waitRelease = false;
		return true;
	}
	Menu& m = g_menus[g_open];
	if ((pressed & SCE_CTRL_CIRCLE) && g_open == ADVANCED) {
		g_open = SETTINGS;
		return true;
	}
	if (pressed & SCE_CTRL_CIRCLE) {
		g_open = -1;
		g_waitRelease = true;
		return true;
	}
	if (pressed & SCE_CTRL_UP)
		m.selected = (m.selected + m.count - 1) % m.count;
	if (pressed & SCE_CTRL_DOWN)
		m.selected = (m.selected + 1) % m.count;
	if (pressed & SCE_CTRL_LTRIGGER)  // a page up or down
		m.selected = m.selected >= kRowsShown ? m.selected - kRowsShown : 0;
	if (pressed & SCE_CTRL_RTRIGGER)
		m.selected = m.selected + kRowsShown < m.count ? m.selected + kRowsShown : m.count - 1;
	// keep the selected row on the screen
	if (m.selected < m.top)
		m.top = m.selected;
	if (m.selected >= m.top + kRowsShown)
		m.top = m.selected - kRowsShown + 1;
	if (m.items[m.selected].shown == OPENS) {
		if (pressed & (SCE_CTRL_CROSS | SCE_CTRL_RIGHT))
			g_open = ADVANCED;
		return true;
	}
	if (pressed & (SCE_CTRL_CROSS | SCE_CTRL_RIGHT))
		step(m.items[m.selected], 1);
	if (pressed & SCE_CTRL_LEFT)
		step(m.items[m.selected], -1);
	return true;
}

// The saved choices (after env.txt's, which they override).
extern "C" void sms_vita_menu_load(void)
{
	for (const Menu& m : g_menus)
		for (int i = 0; m.defaults && i < m.count; i++)
			m.defaults[i] = *m.items[i].value;
	FILE* f = fopen(kFile, "r");
	struct Off { ~Off() { port_tour_on = 0; } } off;
	if (!f) {  // the first start: written with everything at its default
		save();
		return;
	}
	char line[96];
	int version = 0;  // files from before the versions: 0
	while (fgets(line, sizeof line, f)) {
		char* eq = strchr(line, '=');
		if (!eq)
			continue;
		*eq = '\0';
		if (!strcmp(line, "settings_version")) {
			version = atoi(eq + 1);
			continue;
		}
		for (const Menu& m : g_menus) {
			if (m.defaults && version < kSettingsVersion)
				continue;  // saved before this version's defaults: they win
			for (int k = 0; k < m.count; k++) {
				const Item& it = m.items[k];
				if (it.shown == OPENS || strcmp(line, it.key))
					continue;
				const int v = atoi(eq + 1);
				for (int i = 0; i < it.count; i++)
					if (it.choices[i] == v)
						*it.value = v;
				if (it.changed)
					it.changed(*it.value);
			}
		}
	}
	fclose(f);
	if (version < kSettingsVersion) {
		fprintf(stderr, "[vita] settings saved before version %d: the defaults used\n", kSettingsVersion);
		save();
	}
}

extern "C" void GXPC_DrawVitaPanel(const uint8_t* rgba, int w, int h, int x, int y);  // sms-port gx_render.cpp

// Right before the swap, into the screen (vita_gl.cpp).
extern "C" void sms_vita_menu_draw(void)
{
	const int open = g_open;
	if (open < 0)
		return;
	const Menu& m = g_menus[open];
	size_t cells = 24;  // the longest label's
	bool wide = false;  // names as values
	for (int i = 0; i < m.count; i++) {
		cells = strlen(m.items[i].label) > cells ? strlen(m.items[i].label) : cells;
		wide = wide || m.items[i].shown == TOUR;
	}
	const int x0 = 24, y0 = 56, pad = 12, valueCol = int(cells + 2) * kCellW;
	const int shown = m.count < kRowsShown ? m.count : kRowsShown;
	const int w = valueCol + (wide ? 15 : 4) * kCellW + 2 * pad, h = (shown + 3) * kLineH + 2 * pad;
	// what the bitmap shows: redrawn only when this changes
	static uint32_t lastKey = 0;
	uint32_t key = 2166136261u;
	auto mix = [&key](uint32_t v) { key = (key ^ v) * 16777619u; };
	mix(uint32_t(open));
	mix(uint32_t(m.selected));
	mix(uint32_t(m.top));
	for (int i = 0; i < m.count; i++)
		mix(uint32_t(*m.items[i].value));
	const bool redraw = key != lastKey || g_bmpW != w || g_bmpH != h;
	if (redraw) {
		lastKey = key;
		g_bmpW = w;
		g_bmpH = h;
		g_orgX = x0;
		g_orgY = y0;
		color(0.05f, 0.05f, 0.12f, 0.92f);
		rect(x0, y0, w, h);
		color(0.95f, 0.75f, 0.1f);
		text(x0 + pad, y0 + pad, m.title);
		if (shown < m.count) {  // where the shown rows are in the list
			char where[32];
			snprintf(where, sizeof where, "%d-%d OF %d", m.top + 1, m.top + shown, m.count);
			color(0.7f, 0.7f, 0.7f);
			text(x0 + w - pad - int(strlen(where)) * kCellW, y0 + pad, where);
		}
		for (int i = m.top; i < m.top + shown; i++) {
			const Item& it = m.items[i];
			const int y = y0 + pad + (i - m.top + 1) * kLineH + kLineH / 2;
			if (i == m.selected) {
				color(0.2f, 0.3f, 0.6f);
				rect(x0 + pad / 2, y - 3, w - pad, kLineH);
			}
			color(1.0f, 1.0f, 1.0f);
			text(x0 + pad, y, it.label);
			char v[20];
			if (it.shown == OPENS)
				snprintf(v, sizeof v, ">");
			else if (it.shown == ON_OFF)
				snprintf(v, sizeof v, "%s", *it.value ? "ON" : "OFF");
			else if (it.shown == OFF_ON_HALF)
				snprintf(v, sizeof v, "%s", *it.value == 2 ? "HALF" : *it.value ? "ON" : "OFF");
			else if (it.shown == ASPECT)
				snprintf(v, sizeof v, "%s", *it.value ? "16:9" : "4:3");
			else if (it.shown == NUMBER)
				snprintf(v, sizeof v, "%d", *it.value);
			else if (it.shown == TOUR)
				snprintf(v, sizeof v, "%s", kTourNames[*it.value]);
			else if (it.shown == LAPS && *it.value == 0)
				snprintf(v, sizeof v, "NO END");
			else if (it.shown == LAPS)
				snprintf(v, sizeof v, "%d", *it.value);
			else if (it.shown == PERCENT && it.value == &sms_vita_scale_pct && *it.value == 0)
				snprintf(v, sizeof v, "AUTO");
			else if (it.shown == PERCENT)
				snprintf(v, sizeof v, "%d%%", *it.value);
			else
				snprintf(v, sizeof v, "X%d", *it.value);
			// green: changed from the default (the settings' own defaults,
			// as sms_vita_menu_load found them; a cheat's is its first choice)
			const int def = m.defaults ? m.defaults[i] : it.choices[0];
			if (*it.value != def)
				color(0.4f, 1.0f, 0.4f);
			else
				color(0.6f, 0.6f, 0.6f);
			text(x0 + pad + valueCol, y, v);
		}
		color(0.7f, 0.7f, 0.7f);
		text(x0 + pad, y0 + pad + (shown + 2) * kLineH,
		     shown < m.count ? "X: CHANGE  L/R: PAGE  O: BACK" : "CROSS: CHANGE   CIRCLE: CLOSE");
	}
	GXPC_DrawVitaPanel(redraw ? reinterpret_cast<const uint8_t*>(g_bmp) : nullptr, w, h, x0, y0);
}

// STUDY TOUR's comparisons (sms-port port_tour.cpp): the option `i` of these off, or (on) the one that was off back to what it was. Its name.
extern "C" const char* sms_vita_compare(int i, int on)
{
	static const char* const kKeys[] = {"join_pieces",  "short_commands", "clean_fills", "small_passes",    "direct_screen", "lazy_copies", "water_passes",
	                                    "join_particles", "trim_particles", "sky_last",    "batch_shadows", "cull",          "skip_same"};
	const int count = int(sizeof kKeys / sizeof kKeys[0]);
	static const Item* off = nullptr;
	static int was = 0;
	i %= count;
	const Item* it = nullptr;
	for (int k = 0; k < kAdvancedCount; k++)
		if (!strcmp(kAdvanced[k].key, kKeys[i]))
			it = &kAdvanced[k];
	if (off && (on || off != it)) {
		*off->value = was;
		if (off->changed)
			off->changed(was);
		off = nullptr;
	}
	if (!on && it && !off) {
		off = it, was = *it->value;
		*it->value = 0;
		if (it->changed)
			it->changed(0);
	}
	return it ? it->label : "";
}
