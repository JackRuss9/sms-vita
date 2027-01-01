// PS Vita start-up around the PC port's own main() (sms-port src/port_main.cpp).
//
// Everything lives in ux0:data/sms/:
//   *.iso / *.gcm / *.ciso   the disc image (GMSE01, also accepted in rom/)
//   env.txt                  NAME=value lines: the PC port's switches
//                            (SMS_SKIP_MOVIES=1, ...), as environment variables
//   settings.txt, bindings.txt
//   save/                    memory card files
//   sms.log                  the log of the last run
//
// After sms-switch's switch/src/switch_main.cpp (MIT licence).
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>
#include <psp2/rtc.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <string>

// Memory. The game's MEM1 (24 MiB), its ARAM, the platform layer's buffers and
// the graphics layer's copies all come from the newlib heap. The app is built
// with extended memory (ATTRIBUTE2=12 in the VPK's param.sfo), which leaves
// room for this and, later, the GPU's own memory.
// Both are read by name (newlib's start-up, the Vita's loader through the
// module's exports), not by any code link-time optimisation sees: kept and
// left global with used/externally_visible (SMS_VITA_LTO=2 dropped the
// stack size, and the 16 MiB stack with it).
#if defined(__GNUC__) && !defined(__clang__)
#define SMS_VITA_KEEP __attribute__((used, externally_visible))
#else
#define SMS_VITA_KEEP __attribute__((used))
#endif
extern "C" {
SMS_VITA_KEEP unsigned int _newlib_heap_size_user = 192u * 1024u * 1024u;
// The 32-bit port runs the game on the main thread (port_main.cpp), and the
// game keeps large structures on its stack: 8 MiB, as the 64-bit builds give
// their game thread. 8 MiB more under it hold FAST THREAD SWITCH's fiber
// stacks (os_thread.cpp: the kernel ends a thread making a system call on a
// stack outside its own).
SMS_VITA_KEEP unsigned int sceUserMainThreadStackSize = 16u * 1024u * 1024u;
}

#define SMS_VITA_DIR "ux0:data/sms"

namespace {

bool is_disc_image(const char* name)
{
	const char* dot = strrchr(name, '.');
	return dot && (!strcasecmp(dot, ".iso") || !strcasecmp(dot, ".gcm") || !strcasecmp(dot, ".ciso"));
}

std::string find_disc_image()
{
	for (const std::string& dir : {std::string(SMS_VITA_DIR), std::string(SMS_VITA_DIR "/rom")}) {
		DIR* d = opendir(dir.c_str());
		if (!d)
			continue;
		std::string found;
		while (dirent* e = readdir(d)) {
			if (is_disc_image(e->d_name)) {
				found = dir + "/" + e->d_name;
				break;
			}
		}
		closedir(d);
		if (!found.empty())
			return found;
	}
	return std::string();
}

// env.txt: NAME=value lines become environment variables, as a shell would
// set them. # starts a comment.
void load_env_file(const char* path)
{
	FILE* f = fopen(path, "r");
	if (!f) {
		fprintf(stderr, "[vita] no %s (optional)\n", path);
		return;
	}
	char line[2048];
	while (fgets(line, sizeof line, f)) {
		char* s = line;
		while (*s == ' ' || *s == '\t')
			s++;
		if (*s == '#' || *s == '\n' || *s == '\r' || !*s)
			continue;
		char* eq = strchr(s, '=');
		if (!eq)
			continue;
		*eq = 0;
		char* value = eq + 1;
		for (size_t n = strlen(value); n && (value[n - 1] == '\n' || value[n - 1] == '\r' || value[n - 1] == ' ');)
			value[--n] = 0;
		for (size_t n = strlen(s); n && (s[n - 1] == ' ' || s[n - 1] == '\t');)
			s[--n] = 0;
		setenv(s, value, 1);
		fprintf(stderr, "[vita] env.txt: %s=%s\n", s, value);
	}
	fclose(f);
}

// A default for one of the port's switches, unless env.txt set it.
void set_default(const char* name, const char* value)
{
	if (!getenv(name))
		setenv(name, value, 1);
}

void raise_clocks()
{
	scePowerSetArmClockFrequency(444);
	scePowerSetBusClockFrequency(222);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(166);
#ifndef SMS_VITA_COMMIT
#define SMS_VITA_COMMIT "unknown"
#endif
	fprintf(stderr, "[vita] build %s\n", SMS_VITA_COMMIT);
	fprintf(stderr, "[vita] clocks: cpu %d MHz, bus %d MHz, gpu %d MHz, xbar %d MHz\n",
	        scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(),
	        scePowerGetGpuXbarClockFrequency());
}

} // namespace

// The console's time zone offset from UTC at `t`, in seconds (newlib's
// struct tm has no tm_gmtoff); platform/os/os_core.cpp asks for it.
extern "C" long sms_vita_utc_offset(time_t t)
{
	(void)t;
	SceRtcTick utc, local;
	if (sceRtcGetCurrentTick(&utc) < 0 || sceRtcConvertUtcToLocalTime(&utc, &local) < 0)
		return 0;
	return (long)(((long long)local.tick - (long long)utc.tick) / 1000000LL);
}

// The PC port's cheats (sms-port platform/misc/port_cheats.cpp, used by its
// decomp patches), turned on from env.txt: its F9 menu needs a keyboard.
extern "C" int port_cheat_god_mode, port_cheat_infinite_fludd, port_cheat_infinite_lives, port_cheat_moon_jump,
	port_cheat_jump_height, port_cheat_infinite_air, port_cheat_coins_99, port_cheat_freeze_timer,
	port_cheat_grab_durian, port_cheat_all_nozzles, port_cheat_air_fludd, port_cheat_yoshi_juice,
	port_cheat_yoshi_flutter, port_cheat_invincible, port_cheat_strong_melons, port_cheat_any_fruit, port_cheat_boo_fruit, port_cheat_water_seals,
	port_cheat_coaster_laps;

extern "C" int sms_vita_show_fps;          // vita_gl.cpp
extern "C" int sms_vita_scale_pct, sms_vita_dualcore, sms_vita_glthread, sms_vita_fastshade,
	sms_vita_late_yield, sms_vita_widescreen, sms_vita_heat_haze, sms_vita_thread_layout, sms_vita_gpu_buffers, sms_vita_direct_draw;  // vita_menu.cpp
extern "C" int sms_vita_autores;          // vita_menu.cpp: RESOLUTION AUTO
extern "C" void sms_vita_menu_load(void);  // vita_menu.cpp
extern "C" int sms_vita_sound_waits;              // vita_menu.cpp
extern "C" void GXPC_SetYieldInWaits(int on);     // sms-port gx_dualcore.cpp
extern "C" int sms_vita_sound_preempt;            // vita_menu.cpp
extern "C" void GXPC_SetPreemptPoints(int on);    // sms-port gx_api.cpp
extern "C" void GXPC_SetPreemptGap(int us);       // sms-port gx_api.cpp
extern "C" int sms_vita_preempt_gap;              // vita_menu.cpp
extern "C" int sms_vita_dl_reuse, sms_vita_uniform_cache, sms_vita_overlap, sms_vita_lean_irq;  // vita_menu.cpp
extern "C" void port_audio_set_lean_irq(int on);  // sms-port audio/ai.cpp
extern "C" int sms_vita_goop;                     // vita_menu.cpp
extern "C" void GXPC_SetGoopReadback(int on);     // sms-port gx_render.cpp
extern "C" void GXPC_SetFrameOverlap(int on);     // sms-port gx_dualcore.cpp
extern "C" void GXPC_SetDlReuse(int on);          // sms-port gx_api.cpp
extern "C" void GXPC_SetMatDlKeep(int on);        // sms-port gx_api.cpp
extern "C" int sms_vita_mat_dl;                   // vita_menu.cpp
extern "C" int sms_vita_gpu_scenes;               // vita_menu.cpp
extern "C" int sms_vita_gpu_test;                 // vita_menu.cpp
extern "C" int sms_vita_cmpr_dxt;                 // vita_menu.cpp
extern "C" int sms_vita_lean_depth;               // vita_menu.cpp
extern "C" int sms_mtx_neon;                      // sms-port mtx.cpp
extern "C" int sms_vita_zones;                    // vita_menu.cpp
extern "C" int sms_vita_pkt_replay;               // vita_menu.cpp
extern "C" int sms_vita_draw_thread;              // vita_menu.cpp
extern "C" int sms_vita_bilinear_mips;            // vita_menu.cpp
extern "C" void GXPC_SetUniformCache(int on);     // sms-port gx_render.cpp
extern "C" void GXPC_SetMemo(int on);             // sms-port gx_api.cpp
extern "C" int sms_vita_memo;                     // vita_menu.cpp
extern "C" void GXPC_SetSkipSame(int on);         // sms-port gx_api.cpp
extern "C" int port_shadow_batch, sms_vita_matrix_thread, sms_vita_cull;  // vita_menu.cpp, sms-port
extern "C" void GXPC_SetCull(int on);
extern "C" int sms_vita_bg_shaders, sms_vita_skip_same, sms_vita_short_shaders, sms_vita_movie_thread, sms_vita_core3;  // vita_menu.cpp
extern "C" int sms_vita_skip_empty_emitters;      // vita_menu.cpp
extern "C" int sms_vita_show_res;                 // vita_gl.cpp
extern "C" void GXPC_SetSameStateSkip(int on);    // sms-port gx_render.cpp
extern "C" int sms_vita_same_state;               // vita_menu.cpp
extern "C" int sms_vita_fibers;                   // vita_menu.cpp
extern "C" int sms_vita_obj_irq;                  // vita_menu.cpp

static int env_int(const char* name, int def)
{
	const char* v = getenv(name);
	return v && *v ? atoi(v) : def;
}

static void set_cheats()
{
	port_cheat_god_mode = env_int("SMS_CHEAT_HEALTH", 0) != 0;
	port_cheat_infinite_fludd = env_int("SMS_CHEAT_WATER", 0) != 0;
	port_cheat_infinite_lives = env_int("SMS_CHEAT_LIVES", 0) != 0;
	port_cheat_moon_jump = env_int("SMS_CHEAT_MOON_JUMP", 0) != 0;
	const int jump = env_int("SMS_CHEAT_JUMP_HEIGHT", 1);
	port_cheat_jump_height = jump == 2 || jump == 4 || jump == 6 ? jump : 1;
	sms_vita_show_fps = env_int("SMS_VITA_SHOW_FPS", 0) != 0;
	sms_vita_scale_pct = 0;  // RESOLUTION AUTO by default
	if (const char* s = getenv("SMS_GX_SCALE"))
		sms_vita_scale_pct = int(atof(s) * 100.0 + 0.5);
	if (env_int("SMS_VITA_AUTO_RES", 0))
		sms_vita_scale_pct = 0;
	sms_vita_dualcore = env_int("SMS_VITA_DUALCORE", 1) != 0;
	sms_vita_glthread = env_int("SMS_VITA_GL_THREAD", 0) != 0;
	sms_vita_draw_thread = env_int("SMS_VITA_DRAW_THREAD", 1) != 0;
	sms_vita_fastshade = env_int("SMS_VITA_FAST_SHADING", 1);
	if (sms_vita_fastshade < 0 || sms_vita_fastshade > 2)
		sms_vita_fastshade = 1;
	{  // default 0 on the Vita: every frame is late there (tested: music, movies fine)
		const char* s = getenv("SMS_VI_LATE_YIELD");
		const int pct = s && *s ? int(atof(s) * 100.0 + 0.5) : 0;
		sms_vita_late_yield = pct >= 18 ? 25 : pct >= 5 ? 10 : 0;
	}
	{  // SMS_WIDESCREEN=0 (or 4:3, off): the GameCube's 4:3
		const char* w = getenv("SMS_WIDESCREEN");
		sms_vita_widescreen = !(w && (!strcmp(w, "0") || !strcmp(w, "4:3") || !strcmp(w, "off")));
	}
	sms_vita_heat_haze = env_int("SMS_HEAT_HAZE", 0) != 0;
	sms_vita_thread_layout = env_int("SMS_VITA_THREAD_LAYOUT", 1);
	if (sms_vita_thread_layout < 0 || sms_vita_thread_layout > 3)
		sms_vita_thread_layout = 0;
	sms_vita_fibers = env_int("SMS_VITA_FIBERS", 1) != 0;
	sms_vita_obj_irq = env_int("SMS_VITA_OBJ_IRQ", 1) != 0;
	sms_vita_direct_draw = env_int("SMS_VITA_DIRECT_DRAW", 1) != 0;
	sms_vita_dl_reuse = env_int("SMS_VITA_DL_REUSE", 1) != 0;
	sms_vita_mat_dl = env_int("SMS_VITA_MAT_DL_REUSE", 1) != 0;
	sms_vita_uniform_cache = env_int("SMS_VITA_UNIFORM_CACHE", 1) != 0;
	sms_vita_same_state = env_int("SMS_VITA_SAME_STATE", 1) != 0;
	sms_vita_overlap = env_int("SMS_VITA_FRAME_OVERLAP", 1) != 0;
	sms_vita_lean_irq = env_int("SMS_VITA_LEAN_IRQ", 1) != 0;
	sms_vita_goop = env_int("SMS_VITA_GOOP_READBACK", 1) != 0;
	sms_vita_preempt_gap = env_int("SMS_VITA_PREEMPT_GAP", 0);
	if (sms_vita_preempt_gap != 250 && sms_vita_preempt_gap != 500 && sms_vita_preempt_gap != 1000 &&
	    sms_vita_preempt_gap != 2000)
		sms_vita_preempt_gap = 0;
	sms_vita_cmpr_dxt = env_int("SMS_VITA_CMPR_DXT", 1) != 0;
	sms_vita_lean_depth = env_int("SMS_VITA_LEAN_DEPTH", 1) != 0;
	sms_mtx_neon = env_int("SMS_VITA_NEON_MTX", 1) != 0;
	sms_vita_memo = env_int("SMS_GX_MEMO", 1) != 0;
	sms_vita_skip_same = env_int("SMS_VITA_SKIP_SAME", 1) != 0;
	sms_vita_short_shaders = env_int("SMS_VITA_SHORT_SHADERS", 1) != 0;
	port_shadow_batch = env_int("SMS_VITA_SHADOW_BATCH", 1) != 0;
	sms_vita_matrix_thread = env_int("SMS_VITA_JOBS", 1) != 0;
	sms_vita_cull = env_int("SMS_VITA_CULL", 1) != 0;
	sms_vita_bg_shaders = env_int("SMS_VITA_BG_SHADERS", 1) != 0;
	sms_vita_movie_thread = env_int("SMS_VITA_THP_THREAD", 1) != 0;
	sms_vita_core3 = env_int("SMS_VITA_CORE3", 1) != 0;
	sms_vita_skip_empty_emitters = env_int("SMS_VITA_SKIP_EMPTY_EMITTERS", 1) != 0;
	sms_vita_zones = env_int("SMS_GX_ZONES", 0) > 0;
	sms_vita_pkt_replay = env_int("SMS_VITA_PKT_REPLAY", 0) != 0;
	sms_vita_bilinear_mips = env_int("SMS_VITA_BILINEAR_MIPS", 0) != 0;
	sms_vita_gpu_test = env_int("SMS_VITA_GPU_TEST", 0);
	if (sms_vita_gpu_test < 0 || sms_vita_gpu_test > 4)
		sms_vita_gpu_test = 0;
	sms_vita_gpu_scenes = env_int("SMS_VITA_GPU_SCENES", 8);
	if (sms_vita_gpu_scenes != 1 && sms_vita_gpu_scenes != 4)
		sms_vita_gpu_scenes = 8;
	sms_vita_gpu_buffers = env_int("SMS_VITA_GPU_BUFFERS", 4);  // x1 overflowed in the grass, x2 in Noki Bay (GPU crashes)
	if (sms_vita_gpu_buffers != 1 && sms_vita_gpu_buffers != 2)
		sms_vita_gpu_buffers = 4;
	sms_vita_menu_load();  // the menus' saved choices win
	sms_vita_autores = sms_vita_scale_pct == 0;  // AUTO (also when no saved choice set it)
	GXPC_SetYieldInWaits(sms_vita_sound_waits);
	GXPC_SetPreemptPoints(sms_vita_sound_preempt);
	GXPC_SetPreemptGap(sms_vita_preempt_gap);
	GXPC_SetDlReuse(sms_vita_dl_reuse);
	GXPC_SetMatDlKeep(sms_vita_mat_dl);
	GXPC_SetUniformCache(sms_vita_uniform_cache);
	GXPC_SetMemo(sms_vita_memo);
	GXPC_SetSkipSame(sms_vita_skip_same);
	setenv("SMS_VITA_SHORT_SHADERS", sms_vita_short_shaders ? "1" : "0", 1);
	setenv("SMS_VITA_JOBS", sms_vita_matrix_thread ? "1" : "0", 1);
	setenv("SMS_VITA_CULL", sms_vita_cull ? "1" : "0", 1);
	GXPC_SetCull(sms_vita_cull);
	setenv("SMS_VITA_BG_SHADERS", sms_vita_bg_shaders ? "1" : "0", 1);
	setenv("SMS_VITA_THP_THREAD", sms_vita_movie_thread ? "1" : "0", 1);
	setenv("SMS_VITA_CORE3", sms_vita_core3 ? "1" : "0", 1);
	GXPC_SetSameStateSkip(sms_vita_same_state);
	GXPC_SetFrameOverlap(sms_vita_overlap);
	port_audio_set_lean_irq(sms_vita_lean_irq);
	GXPC_SetGoopReadback(sms_vita_goop);
	// the menu's resolution and dual core, for the renderer and sms_gx
	char scale[16];
	snprintf(scale, sizeof scale, "%.3f", sms_vita_scale_pct ? sms_vita_scale_pct / 100.0 : 1.0);  // AUTO starts at 100%
	setenv("SMS_GX_SCALE", scale, 1);
	setenv("SMS_VITA_AUTO_RES", sms_vita_scale_pct ? "0" : "1", 1);
	setenv("SMS_VITA_DUALCORE", sms_vita_dualcore ? "1" : "0", 1);
	// DRAW THREAD runs the draws on the GL thread: it needs the GL thread
	setenv("SMS_VITA_GL_THREAD", sms_vita_glthread || sms_vita_draw_thread ? "1" : "0", 1);
	setenv("SMS_VITA_DRAW_THREAD", sms_vita_draw_thread ? "1" : "0", 1);
	char level[4];
	snprintf(level, sizeof level, "%d", sms_vita_fastshade);
	setenv("SMS_VITA_FAST_SHADING", level, 1);
	char share[16];
	snprintf(share, sizeof share, "%.2f", sms_vita_late_yield / 100.0);
	setenv("SMS_VI_LATE_YIELD", share, 1);
	if (!sms_vita_widescreen)
		setenv("SMS_WIDESCREEN", "0", 1);
	else {
		const char* w = getenv("SMS_WIDESCREEN");
		if (!w || !*w || !strcmp(w, "0") || !strcmp(w, "4:3") || !strcmp(w, "off"))
			setenv("SMS_WIDESCREEN", "16:9", 1);
	}
	setenv("SMS_HEAT_HAZE", sms_vita_heat_haze ? "1" : "0", 1);
	{
		char layout[4];
		snprintf(layout, sizeof layout, "%d", sms_vita_thread_layout);
		setenv("SMS_VITA_THREAD_LAYOUT", layout, 1);
	}
	setenv("SMS_VITA_FIBERS", sms_vita_fibers ? "1" : "0", 1);
	setenv("SMS_VITA_CMPR_DXT", sms_vita_cmpr_dxt ? "1" : "0", 1);
	setenv("SMS_VITA_LEAN_DEPTH", sms_vita_lean_depth ? "1" : "0", 1);
	setenv("SMS_VITA_PKT_REPLAY", sms_vita_pkt_replay ? "1" : "0", 1);
	setenv("SMS_VITA_BILINEAR_MIPS", sms_vita_bilinear_mips ? "1" : "0", 1);
	// PERF ZONES: the detailed timers (they cost some speed: measurement runs only)
	if (sms_vita_zones)
		setenv("SMS_GX_ZONES", "1", 1);
	else
		unsetenv("SMS_GX_ZONES");
	{
		char t[4];
		snprintf(t, sizeof t, "%d", sms_vita_gpu_test);
		setenv("SMS_VITA_GPU_TEST", t, 1);
	}
	fprintf(stderr,
	        "[vita] settings: resolution %d%% (0: auto), dual core %s, GL thread %s, draw thread %s, fast shading %s, late frame background "
	        "%d%%, screen %s, heat shimmer %s, thread layout %d, fast thread switch %s, GPU buffers x%d, GPU scenes %d, CMPR as DXT1 %s, lean depth %s, packet replay %s, bilinear mips %s, GPU test %d, sound check gap %d us, sound checks in objects %s, direct draw %s, DL reuse %s, mat DL reuse %s, uniform cache %s, same-state draws %s, frame overlap %s, lean irq checks %s, goop readback %s, NEON matrices %s, GX reinit cache %s, skip unchanged %s, short shaders %s, background shaders %s, batch shadows %s, matrix thread %s, skip off-screen %s, movie thread %s, fourth core %s, skip empty emitters %s, resolution shown %d, perf zones %s, fps shown %d\n",
	        sms_vita_scale_pct, sms_vita_dualcore ? "on" : "off", sms_vita_glthread ? "on" : "off", sms_vita_draw_thread ? "on" : "off",
	        sms_vita_fastshade == 2 ? "half" : sms_vita_fastshade ? "on" : "off", sms_vita_late_yield,
	        sms_vita_widescreen ? "16:9" : "4:3", sms_vita_heat_haze ? "on" : "off", sms_vita_thread_layout, sms_vita_fibers ? "on" : "off",
	        sms_vita_gpu_buffers, sms_vita_gpu_scenes, sms_vita_cmpr_dxt ? "on" : "off", sms_vita_lean_depth ? "on" : "off", sms_vita_pkt_replay ? "on" : "off", sms_vita_bilinear_mips ? "on" : "off", sms_vita_gpu_test, sms_vita_preempt_gap, sms_vita_obj_irq ? "on" : "off", sms_vita_direct_draw ? "on" : "off",
	        sms_vita_dl_reuse ? "on" : "off", sms_vita_mat_dl ? "on" : "off", sms_vita_uniform_cache ? "on" : "off", sms_vita_same_state ? "on" : "off",
	        sms_vita_overlap ? "on" : "off", sms_vita_lean_irq ? "on" : "off",
	        sms_vita_goop ? "on" : "off", sms_mtx_neon ? "on" : "off", sms_vita_memo ? "on" : "off", sms_vita_skip_same ? "on" : "off", sms_vita_short_shaders ? "on" : "off", sms_vita_bg_shaders ? "on" : "off", port_shadow_batch ? "on" : "off", sms_vita_matrix_thread ? "on" : "off", sms_vita_cull ? "on" : "off", sms_vita_movie_thread ? "on" : "off", sms_vita_core3 ? "on" : "off", sms_vita_skip_empty_emitters ? "on" : "off", sms_vita_show_res, sms_vita_zones ? "on" : "off", sms_vita_show_fps);
	if (port_cheat_god_mode || port_cheat_infinite_fludd || port_cheat_infinite_lives || port_cheat_moon_jump ||
	    port_cheat_jump_height != 1 || port_cheat_infinite_air || port_cheat_coins_99 || port_cheat_freeze_timer ||
	    port_cheat_grab_durian || port_cheat_all_nozzles || port_cheat_air_fludd || port_cheat_yoshi_juice ||
	    port_cheat_yoshi_flutter || port_cheat_invincible || port_cheat_strong_melons || port_cheat_any_fruit || port_cheat_boo_fruit || port_cheat_water_seals || port_cheat_coaster_laps != 3)
		fprintf(stderr, "[vita] cheats: health %d, water %d, lives %d, moon jump %d, jump height x%d, air %d, 99 coins %d, freeze timers %d, "
		        "god %d, durians %d, all nozzles %d, fludd in air %d, yoshi juice %d, yoshi flutter %d, watermelons %d, any fruit %d, king boo fruit %d, water seals %d, coaster laps %d\n",
		        port_cheat_god_mode, port_cheat_infinite_fludd, port_cheat_infinite_lives, port_cheat_moon_jump,
		        port_cheat_jump_height, port_cheat_infinite_air, port_cheat_coins_99, port_cheat_freeze_timer,
		        port_cheat_invincible, port_cheat_grab_durian, port_cheat_all_nozzles, port_cheat_air_fludd,
		        port_cheat_yoshi_juice, port_cheat_yoshi_flutter, port_cheat_strong_melons, port_cheat_any_fruit, port_cheat_boo_fruit, port_cheat_water_seals, port_cheat_coaster_laps);
}

// Before the game's constructors and main(): the log, the clocks, env.txt and
// the paths the port reads.
__attribute__((constructor(101))) static void vita_start(void)
{
	sceIoMkdir(SMS_VITA_DIR, 0777); // fails harmlessly if it exists
	// stdout and stderr both go to sms.log, written at once (no buffering), so
	// the log survives a crash or the app being closed from the home screen.
	if (FILE* fresh = fopen(SMS_VITA_DIR "/sms.log", "w"))
		fclose(fresh);
	if (freopen(SMS_VITA_DIR "/sms.log", "a", stdout))
		setvbuf(stdout, NULL, _IONBF, 0);
	if (freopen(SMS_VITA_DIR "/sms.log", "a", stderr))
		setvbuf(stderr, NULL, _IONBF, 0);
	fprintf(stderr, "=== Super Mario Sunshine for PS Vita (" SMS_VITA_DIR "/sms.log) ===\n");
	raise_clocks();

	load_env_file(SMS_VITA_DIR "/env.txt");
	set_cheats();
	setenv("HOME", SMS_VITA_DIR, 0);
	setenv("XDG_DATA_HOME", SMS_VITA_DIR "/save", 0);
	setenv("XDG_CACHE_HOME", SMS_VITA_DIR "/cache", 0);
	set_default("SMS_SAVE_DIR", SMS_VITA_DIR "/save");
	set_default("SMS_SETTINGS", SMS_VITA_DIR "/settings.txt");
	set_default("SMS_BINDINGS", SMS_VITA_DIR "/bindings.txt");
	// Gameplay at the GameCube's 30 fps (the PC port's default is 60: twice
	// the work per second).
	set_default("SMS_FRAME_RATE", "30");
	// No HD texture packs: they are far larger than the Vita's memory.
	set_default("SMS_TEXTURE_PACKS", "0");
	// sms_gx's GL thread stays off unless SMS_VITA_GL_THREAD asks for it (the
	// Vita path starts it itself, gx_platform.cpp)
	{
		const char* gt = getenv("SMS_VITA_GL_THREAD");
		set_default("SMS_GX_GL_THREAD", gt && *gt && strcmp(gt, "0") != 0 ? "1" : "0");
	}
	// Dual core: GX drawn on a render thread of its own (sms-port
	// gx_dualcore.cpp); SMS_VITA_DUALCORE=0 in env.txt draws on the game's
	// thread as before. Not with the GL thread.
	{
		const char* dc = getenv("SMS_VITA_DUALCORE");
		set_default("SMS_GX_DUALCORE", dc && *dc ? dc : "1");
	}
	set_default("SMS_QUIET_STUBS", "1");
	// The most playable settings (env.txt can change each): the wide view,
	// and no heat-wave shimmer (its extra screen copies cost the Vita several
	// ms a frame in Delfino and at the airport).
	set_default("SMS_WIDESCREEN", "16:9");
	set_default("SMS_HEAT_HAZE", "0");
	if (!getenv("SMS_DISC_IMAGE") && !getenv("SMS_DISC_ROOT")) {
		const std::string disc = find_disc_image();
		if (!disc.empty()) {
			setenv("SMS_DISC_IMAGE", disc.c_str(), 1);
			fprintf(stderr, "[vita] disc image: %s\n", disc.c_str());
		} else {
			fprintf(stderr, "[vita] no disc image (.iso, .gcm, .ciso) in " SMS_VITA_DIR " or " SMS_VITA_DIR
			                "/rom\n");
		}
	}
}
