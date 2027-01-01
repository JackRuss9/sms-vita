// Performance report for the PS Vita build, every 5 seconds in sms.log:
//   [vita] perf: N display frames/s (game frames drawn), the CPU each thread
//   used (100% = one whole core), and memory in use.
// Threads are numbered as they start (the port creates them with
// pthread_create, wrapped here: -Wl,--wrap=pthread_create); the main thread,
// which runs the game's boot thread, is "Main".
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <atomic>
#include <pthread.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

extern "C" uint32_t GXPC_FrameCount(void);
extern "C" unsigned long long sms_vita_prof_now(void);  // below
// sms-port os_thread.cpp: per game thread (entry function; 1 = the main thread) its running time and turns
extern "C" int port_os_thread_times(void** funcs, unsigned long long* run_us, unsigned* turns, int max,
                                    unsigned long long* handoff_us, unsigned* handoffs);
extern "C" unsigned long long port_os_irq_wait_max(void** func, void** from, void** to);           // sms-port os_thread.cpp
extern "C" unsigned port_audio_dry_stats(unsigned* total_ms, unsigned* longest_ms);  // sms-port ai.cpp
// The J3D census (decomp-patches zzzzzzzz-vita-99), with SMS_GX_ZONES=1:
// the materials and shapes J3D draws, per frame in the report.
namespace {
std::atomic<uint32_t> g_cMat{0}, g_cStages[5], g_cTexGens[4], g_cMatDl{0}, g_cMatDlSame{0};
std::atomic<uint32_t> g_cShapes{0}, g_cCpuSkin{0}, g_cRigid{0}, g_cMulti{0}, g_cRigidBytes{0}, g_cMultiBytes{0};
}
// The detailed timers (objects, zones, census): with SMS_GX_ZONES=1, or for a while (STUDY TOUR).
static int g_detail = -1;
static int detailOn()
{
	if (g_detail < 0) {
		const char* e = getenv("SMS_GX_ZONES");
		g_detail = e && e[0] == '1';
	}
	return g_detail;
}
extern "C" int sms_vita_census_on(void)
{
	return detailOn();
}
extern "C" void sms_vita_census_mat(int tevStages, int texGens)
{
	g_cMat.fetch_add(1, std::memory_order_relaxed);
	g_cStages[tevStages < 1 ? 0 : tevStages > 4 ? 4 : tevStages].fetch_add(1, std::memory_order_relaxed);
	g_cTexGens[texGens > 3 ? 3 : texGens < 0 ? 0 : texGens].fetch_add(1, std::memory_order_relaxed);
}
extern "C" void sms_vita_census_matdl(int same)
{
	g_cMatDl.fetch_add(1, std::memory_order_relaxed);
	if (same)
		g_cMatDlSame.fetch_add(1, std::memory_order_relaxed);
}
extern "C" void sms_vita_census_shape(int rigidGroups, int multiGroups, int rigidBytes, int multiBytes, int cpuSkin)
{
	g_cShapes.fetch_add(1, std::memory_order_relaxed);
	g_cCpuSkin.fetch_add(uint32_t(cpuSkin), std::memory_order_relaxed);
	g_cRigid.fetch_add(uint32_t(rigidGroups), std::memory_order_relaxed);
	g_cMulti.fetch_add(uint32_t(multiGroups), std::memory_order_relaxed);
	g_cRigidBytes.fetch_add(uint32_t(rigidBytes), std::memory_order_relaxed);
	g_cMultiBytes.fetch_add(uint32_t(multiBytes), std::memory_order_relaxed);
}

extern "C" float GXPC_GetScale(void);
extern "C" int GXPC_TextureCensus(char* out, int size);  // sms-port gx_texture.cpp
// The graphics layer's own timers (sms-port platform/gx, gx_pc.h).
struct GXPCTimes {
	double gx, vertices, draws, textures, copies, peeks, gpuWait, present, swap, idle;
};
struct GXPCStats {
	uint32_t draws, vertices, shaderCompiles, textureUploads, efbCopies;
};
extern "C" void GXPC_GetTimes(GXPCTimes* out);
extern "C" void GXPC_SetDetailedTimers(int on);
extern "C" void GXPC_GetLastFrameStats(GXPCStats* out);
// vitaGL's own draw timers (vita/vitagl-patches/0006): its set-up of each
// draw, and the time in sceGxmDraw (long when the GPU's buffers are full).
extern "C" void vglSmsDrawTimes(uint64_t* setup_us, uint64_t* gxm_us, uint32_t* draws);
// vita/vitagl-patches/0007: layout misses, vertex/fragment program patches, index scans
extern "C" void vglSmsDrawCounts(uint32_t* out);
// vita/vitagl-patches/0009 (with SMS_GX_ZONES=1): the GPU's busy time, longest scene, scenes
extern "C" void vglSmsGpuTimes(uint64_t* busy_us, uint64_t* longest_us, uint32_t* scenes);
extern "C" void vglSmsGxmWaits(uint64_t* us, uint32_t* n);
extern "C" int sms_vita_direct_draw;
// sms-port gx_fifo.cpp: the render thread's time and vertices for J3D's drawing
extern "C" void GXPC_GetJ3DRender(double* seconds, uint64_t* j3dVerts, uint64_t* allVerts);
extern "C" void GXPC_GetMemoStats(unsigned* hits, unsigned* records, unsigned* checks, int* broken);
extern "C" int GXPC_GetZones(const char** names, double* seconds, unsigned* calls, int max);
extern "C" void GXPC_GetZonesJ3D(double* seconds);  // the next GXPC_GetZones fills it: J3D's part
extern "C" void GXPC_GetZonesJ3DCalls(unsigned* calls);  // and the calls and counts
extern "C" void GXPC_GetDualCoreTimes(double* busy, double* wait, double* megabytes, uint32_t* syncs);

extern "C" float GXPC_GetScale(void);
extern "C" void GXPC_SetScale(float scale);
extern "C" double GXPC_GpuWaitSeconds(void);       // sms-port gx_render.cpp
extern "C" void port_os_dump_threads(unsigned lo, unsigned hi);  // sms-port os_thread.cpp
extern "C" void GXPC_DumpHangState(void (*out)(const char*));  // sms-port gx_dualcore.cpp
static void hang_out(const char* s) { fputs(s, stderr); }
// The log on the memory card: written unbuffered, but the file's new size is
// only recorded when it is closed. If the Vita has to be switched off (a
// freeze that the PS button cannot leave), everything since it was opened is
// lost. So the report closes and reopens it every 5 s, and after a hang
// report: at worst the last 5 s are lost.
static void commit_log(void)
{
	fflush(stdout);
	fflush(stderr);
	if (freopen("ux0:data/sms/sms.log", "a", stderr))
		setvbuf(stderr, NULL, _IONBF, 0);
	if (freopen("ux0:data/sms/sms.log", "a", stdout))
		setvbuf(stdout, NULL, _IONBF, 0);
}
extern "C" double GXPC_GlThreadWaitSeconds(void);  // the same
extern "C" int sms_vita_autores;        // vita_menu.cpp: RESOLUTION AUTO
extern "C" int sms_vita_gl_ready(void);  // vita_gl.cpp
extern "C" void vglSmsGpuTimer(int on);
extern "C" void GXPC_SetZones(int on);                                                   // sms-port gx_render.cpp
extern "C" void GXPC_GetGpuSaved(unsigned o[16]);
extern "C" void GXPC_GetCulled(unsigned* shapes, unsigned* runs, unsigned* verts);  // the same
extern "C" unsigned sms_vita_jobs_run[2];                                                // sms-port port_jobs.cpp
extern "C" int port_tour_on;                                                             // sms-port port_tour.cpp

namespace {

// The GPU timer's figures are taken (and reset) by vglSmsGpuTimes; the report
// and RESOLUTION AUTO both read them, so they add up here.
pthread_mutex_t g_gpuMtx = PTHREAD_MUTEX_INITIALIZER;
uint64_t g_gpuBusyTotal = 0, g_gpuLongest = 0;
uint32_t g_gpuScenesTotal = 0;
void gpuPoll(uint64_t* busyTotal, uint32_t* scenesTotal, uint64_t* longestTake)
{
	pthread_mutex_lock(&g_gpuMtx);
	uint64_t busy = 0, longest = 0;
	uint32_t scenes = 0;
	vglSmsGpuTimes(&busy, &longest, &scenes);
	g_gpuBusyTotal += busy;
	g_gpuScenesTotal += scenes;
	if (longest > g_gpuLongest)
		g_gpuLongest = longest;
	*busyTotal = g_gpuBusyTotal;
	*scenesTotal = g_gpuScenesTotal;
	if (longestTake) {
		*longestTake = g_gpuLongest;
		g_gpuLongest = 0;
	}
	pthread_mutex_unlock(&g_gpuMtx);
}

// Time per stage of the game's frame (TMarDirector::direct, decomp-patches
// zzzzzzz-vita-90-director-timers), in microseconds since the last report.
const char* const kStages[] = {"hits",   "move",   "unk30", "movement", "anim", "last tick",
                               "unk40",  "unk38",  "unk3C", "gx list",  "silhouette", "gx post",
                               // vglSwapBuffers (vita_gl.cpp), inside a stage above: waits for the GPU
                               "(swap)",
                               // port_vi_frame_wait (sms-port vi.cpp), between frames: all of it, and
                               // the late frame's share given to lower-priority threads
                               "(frame wait)", "(late yield)",
                               // J3D materials' display lists (decomp-patches zzzzzzzz-vita-93),
                               // inside "gx list"/"anim" above
                               "(mat DL)",
                               // J3D (decomp-patches zzzzzzzz-vita-94): packet drawing (J3DDrawBuffer::draw),
                               // model calc and view calc, inside the stages above
                               "(J3D draw)", "(J3D calc)", "(J3D view)",
                               // port_irq_check (sms-port os_thread.cpp): interrupts and the threads they
                               // woke (the game's sound code) run at GX calls, inside the stages above
                               "(irq turns)",
                               // the part of "(irq turns)" inside "(J3D draw)"
                               "(irq in J3D draw)",
                               // ReInitializeGX and TLightCommon::setLight (decomp-patches
                               // zzzzzzzz-vita-9C; the second holds a call of the first),
                               // without the sound's turns inside them when those are timed
                               "(GX reinit)", "(set light)",
                               // the particles (decomp-patches zzzzzzzz-vita-9F): calculation and
                               // drawing (JPAEmitterManager's per group, without the sound's turns),
                               // then counts only: emitters and particles drawn
                               "(particle calc)", "(particle draw)", "(emitters drawn)", "(particles drawn)"};
constexpr int kSwapStage = 12;
constexpr int kStageCount = sizeof kStages / sizeof kStages[0];
std::atomic<uint64_t> g_stage[kStageCount];
std::atomic<uint64_t> g_irqTotal{0};
std::atomic<uint64_t> g_swapTotal{0};  // all of "(swap)" so far (us), for AUTO  // all of "(irq turns)" so far, for the object timers
struct ObjStat {
	const void* vt;
	uint64_t self, irq;
	uint32_t calls;
};
struct ObjFrame {
	const void* vt;
	uint64_t seg, irqSeg;
};
constexpr int kObjSlots = 1024;
ObjStat g_obj[kObjSlots];
std::atomic<int> g_objReset{0};
std::atomic<uint32_t> g_stageCalls[kStageCount];

struct Thread {
	std::atomic<SceUID> uid{-1};
	char name[16] = {};
	uint64_t lastRun = 0;
};
constexpr int kMaxThreads = 32;
Thread g_threads[kMaxThreads];
std::atomic<int> g_count{0};

void register_thread(SceUID uid, const char* name)
{
	const int i = g_count.fetch_add(1);
	if (i >= kMaxThreads)
		return;
	snprintf(g_threads[i].name, sizeof g_threads[i].name, "%s", name);
	g_threads[i].uid.store(uid, std::memory_order_release);
}

struct Start {
	void* (*fn)(void*);
	void* arg;
	int index;
};

void* trampoline(void* p)
{
	Start s = *(Start*)p;
	free(p);
	char name[16];
	snprintf(name, sizeof name, "T%d", s.index);
	register_thread(sceKernelGetThreadId(), name);
	fprintf(stderr, "[vita] thread %s started (entry %p)\n", name, (void*)s.fn);
	return s.fn(s.arg);
}

std::atomic<int> g_started{0};

// STUDY TOUR (sms-port platform/misc/port_tour.cpp): a report when it asks for one, with its name.
SceUID g_ask = -1;
char g_label[224];
std::atomic<uint32_t> g_fr{0}, g_fr35{0}, g_fr50{0}, g_frMax{0};  // frames, over 35 and 50 ms, the longest (us)

int g_say = 2;  // how much of the report is written
__attribute__((format(printf, 2, 3))) void say(int level, const char* fmt, ...)
{
	if (level > g_say)
		return;
	va_list v;
	va_start(v, fmt);
	vfprintf(stderr, fmt, v);
	va_end(v);
}

int report_thread(SceSize, void*)
{
	GXPC_SetDetailedTimers(1);
	uint64_t last = sceKernelGetProcessTimeWide();
	uint32_t lastFrames = GXPC_FrameCount();
	GXPCTimes lastT;
	GXPC_GetTimes(&lastT);

	for (;;) {
		SceUInt wait = 5 * 1000 * 1000;
		const bool asked = sceKernelWaitSema(g_ask, 1, &wait) >= 0;
		if (!asked && port_tour_on && GXPC_FrameCount() != lastFrames) {
			commit_log();
			continue;  // (the time goes to the report the tour asks for)
		}
		const uint64_t now = sceKernelGetProcessTimeWide();
		const uint32_t frames = GXPC_FrameCount();
		const double seconds = (now - last) / 1e6;
		{  // a hang (no frame for 10 s): where the game's threads wait, now and every 60 s
			static int still = 0;
			still = frames == lastFrames ? still + 1 : 0;
			if (still == 2 || (still > 2 && still % 12 == 2)) {
				const unsigned anchor = (unsigned)(uintptr_t)&sms_vita_prof_now;
				const unsigned lo = anchor & 0xFF000000u, hi = lo + 0x01000000u;
				fprintf(stderr, "[vita] no frame for %d s: the game's threads (sms_vita_prof_now at 0x%08x)\n", still * 5,
				        anchor);
				for (int k = 0; k < 3; k++) {
					GXPC_DumpHangState(hang_out);
					port_os_dump_threads(lo, hi);
					commit_log();
					sceKernelDelayThread(100 * 1000);
				}
			}
		}
		// (the tour's comparisons: a few lines each; between them: none)
		g_say = !asked ? 2 : !strncmp(g_label, "skip", 4) ? 0 : !strncmp(g_label, "compare", 7) ? 1 : 2;
		if (asked)
			say(1, "[study] window %s\n", g_label);
		{
			static unsigned ls = 0, lr = 0, lv = 0, lj[2] = {0, 0};
			unsigned sh = 0, rn = 0, vt = 0;
			GXPC_GetCulled(&sh, &rn, &vt);
			const unsigned j0 = sms_vita_jobs_run[0], j1 = sms_vita_jobs_run[1];
			const double d = frames - lastFrames ? frames - lastFrames : 1;
			const uint32_t n = g_fr.exchange(0), n35 = g_fr35.exchange(0), n50 = g_fr50.exchange(0), mx = g_frMax.exchange(0);
			say(1,
			        "[vita] frames: %u, over 35 ms %u, over 50 ms %u, longest %.1f ms; off the screen per frame: %.0f shapes, %.0f runs "
			        "(%.0f vertices); matrix jobs per frame: %.0f on their core, %.0f on the game's\n",
			        n, n35, n50, mx / 1000.0, (sh - ls) / d, (rn - lr) / d, (vt - lv) / d, (j0 - lj[0]) / d, (j1 - lj[1]) / d);
			ls = sh, lr = rn, lv = vt, lj[0] = j0, lj[1] = j1;
			static unsigned was[16];
			unsigned o[16];
			GXPC_GetGpuSaved(o);
			say(2,
			        "[vita] gpu work left out per frame: %.1f fills, %.1f more cut, %.1f copies; %.0f particles in %.0f draws, %.1f cut; "
			        "shared vertices: %u lists, %u triangles, %u vertices made %u\n",
			        (o[0] - was[0]) / d, (o[1] - was[1]) / d, (o[2] - was[2]) / d, (o[3] - was[3]) / d, (o[4] - was[4]) / d, (o[5] - was[5]) / d,
			        o[6], o[8], o[7], o[9]);
			say(2,
			        "[vita] joined per frame: %.0f pieces in %.0f draws; named: %.1f waits a frame; textures in the GPU's order: %u (%u of two bytes, %u DXT5)\n",
			        (o[10] - was[10]) / d, (o[11] - was[11]) / d, (o[12] - was[12]) / d, o[13], o[14], o[15]);
			memcpy(was, o, sizeof was);
		}
		char line[768];
		int used = snprintf(line, sizeof line, "[vita] perf over %.1f s: %.2f frames/s (resolution %.0f%%);", seconds,
		                    seconds > 0 ? (frames - lastFrames) / seconds : 0.0, 100.0 * GXPC_GetScale());
		const int n = g_count.load() < kMaxThreads ? g_count.load() : kMaxThreads;
		double total = 0;
		for (int i = 0; i < n && used < (int)sizeof line; i++) {
			const SceUID uid = g_threads[i].uid.load(std::memory_order_acquire);
			SceKernelThreadInfo info;
			memset(&info, 0, sizeof info);
			info.size = sizeof info;
			if (uid < 0 || sceKernelGetThreadInfo(uid, &info) < 0)
				continue;
			const uint64_t run = info.runClocks;
			const double pct = 100.0 * (run - g_threads[i].lastRun) / (double)(now - last);
			g_threads[i].lastRun = run;
			if (pct < 0.5)
				continue; // idle threads are left out
			total += pct;
			used += snprintf(line + used, sizeof line - used, " %s %.0f%%", g_threads[i].name, pct);
		}
		if (used < (int)sizeof line)
			used += snprintf(line + used, sizeof line - used, "; all threads %.0f%%", total);
		const struct mallinfo mi = mallinfo();
		SceKernelFreeMemorySizeInfo fm;
		memset(&fm, 0, sizeof fm);
		fm.size = sizeof fm;
		sceKernelGetFreeMemorySize(&fm);
		if (used < (int)sizeof line)
			snprintf(line + used, sizeof line - used, "; heap %.1f MB used; free user %.1f MB, cdram %.1f MB",
			         mi.uordblks / 1048576.0, fm.size_user / 1048576.0, fm.size_cdram / 1048576.0);
		say(1, "%s\n", line);
		// Where the game thread's time went inside the graphics layer, as a
		// share of the interval (the layer resets its switch at start-up, so
		// it is set again each time), and the last frame's work.
		// (the breakdown only with SMS_VITA_PERF_DETAIL=1: its clock reads, per
		// texture bind and per primitive, slowed the game itself)
		static const bool detail = [] {
			const char* e = getenv("SMS_VITA_PERF_DETAIL");
			return e && *e && strcmp(e, "0") != 0;
		}();
		if (detail)
			GXPC_SetDetailedTimers(1);
		GXPCTimes t;
		GXPC_GetTimes(&t);
		GXPCStats st;
		GXPC_GetLastFrameStats(&st);
		const double wall = seconds > 0 ? seconds : 1;
		if (!detail)
			say(1, "[vita] gx %.0f%%; last frame: %u draws, %u vertices, %u texture uploads, %u shader compiles\n",
			        100 * (t.gx - lastT.gx) / wall, st.draws, st.vertices, st.textureUploads, st.shaderCompiles);
		else
		say(2,
		        "[vita] gx %.0f%% (vertices %.0f%%, draws %.0f%%, textures %.0f%%, copies %.0f%%, peeks %.0f%%); "
		        "last frame: %u draws, %u vertices, %u texture uploads, %u shader compiles\n",
		        100 * (t.gx - lastT.gx) / wall, 100 * (t.vertices - lastT.vertices) / wall,
		        100 * (t.draws - lastT.draws) / wall, 100 * (t.textures - lastT.textures) / wall,
		        100 * (t.copies - lastT.copies) / wall, 100 * (t.peeks - lastT.peeks) / wall, st.draws,
		        st.vertices, st.textureUploads, st.shaderCompiles);
		const double gxSec = t.gx - lastT.gx;
		lastT = t;
		// Dual core: how busy the render thread was, how long the game's
		// thread waited for it, the commands handed over and the waits for
		// results (EFB reads, GXDrawDone), per displayed frame.
		{
			static double lastBusy = 0, lastWait = 0, lastMb = 0;
			static uint32_t lastSyncs = 0;
			double busy, wait, mb;
			uint32_t syncs;
			GXPC_GetDualCoreTimes(&busy, &wait, &mb, &syncs);
			if (busy > 0) {
				const uint32_t nfr = frames - lastFrames ? frames - lastFrames : 1;
				static double lastGpuWait = 0, lastGlWait = 0;
				const double gpuWait = GXPC_GpuWaitSeconds(), glWait = GXPC_GlThreadWaitSeconds();
				say(1,
				        "[vita] dual core: render thread %.0f%% busy, %.1f ms/frame; game waited %.1f ms/frame; "
				        "%.0f KiB/frame of commands; %.1f syncs/frame; waits for the GL thread %.1f, for the GPU %.1f ms/frame\n",
				        100 * (busy - lastBusy) / wall, 1000 * (busy - lastBusy) / nfr, 1000 * (wait - lastWait) / nfr,
				        1024 * (mb - lastMb) / nfr, double(syncs - lastSyncs) / nfr, 1000 * (glWait - lastGlWait) / nfr,
				        1000 * (gpuWait - lastGpuWait) / nfr);
				lastGpuWait = gpuWait;
				lastGlWait = glWait;
			}
			lastBusy = busy;
			lastWait = wait;
			lastMb = mb;
			lastSyncs = syncs;
		}
		// The frame's stages, in milliseconds per displayed frame.
		const uint32_t nf = frames - lastFrames ? frames - lastFrames : 1;
		char stages[1536];
		int su = snprintf(stages, sizeof stages, "[vita] ms per frame:");
		double sum = 0;
		for (int i = 0; i < kStageCount && su < (int)sizeof stages; i++) {
			const uint64_t us = g_stage[i].exchange(0);
			const uint32_t calls = g_stageCalls[i].exchange(0);
			const double ms = us / 1000.0 / nf;
			if (i < kSwapStage)
				sum += ms;
			if (calls)
				su += snprintf(stages + su, sizeof stages - su, " %s %.1f (x%.1f)", kStages[i], ms, (double)calls / nf);
		}
		if (su < (int)sizeof stages)
			snprintf(stages + su, sizeof stages - su, "; stages %.1f of %.1f ms", sum, 1000.0 * seconds / nf);
		say(2, "%s\n", stages);
		{
			uint64_t setupUs = 0, gxmUs = 0;
			uint32_t draws = 0;
			vglSmsDrawTimes(&setupUs, &gxmUs, &draws);
			{
				// GX REINIT CACHE (sms-port gx_api.cpp)
				static unsigned lastHits = 0, lastRecords = 0, lastChecks = 0;
				unsigned hits = 0, records = 0, checks = 0;
				int broken = 0;
				GXPC_GetMemoStats(&hits, &records, &checks, &broken);
				if (hits != lastHits || records != lastRecords || broken)
					say(2, "[vita] GX reinit cache per frame: copied x%.1f, recorded x%.1f, checked x%.2f%s\n",
					        double(hits - lastHits) / nf, double(records - lastRecords) / nf, double(checks - lastChecks) / nf,
					        broken ? " (OFF: a check differed)" : "");
				lastHits = hits;
				lastRecords = records;
				lastChecks = checks;
			}
			{
				double j3dSec = 0;
				uint64_t j3dV = 0, allV = 0;
				GXPC_GetJ3DRender(&j3dSec, &j3dV, &allV);
				say(2, "[vita] J3D on the render thread: %.1f ms per frame, %.0f of %.0f vertices per frame\n",
				        j3dSec * 1000.0 / nf, (double)j3dV / nf, (double)allV / nf);
			}
			uint32_t cnt[4];
			vglSmsDrawCounts(cnt);
			if (draws)
				say(1,
				        "[vita] vitaGL per frame (direct draw %s): draw set-up %.1f ms, sceGxmDraw %.1f ms, %.0f draws; "
				        "layout misses %.1f, vertex patches %.1f, fragment patches %.1f, index scans %.1f\n",
				        sms_vita_direct_draw ? "on" : "off", setupUs / 1000.0 / nf, gxmUs / 1000.0 / nf,
				        (double)draws / nf, (double)cnt[0] / nf, (double)cnt[1] / nf, (double)cnt[2] / nf,
				        (double)cnt[3] / nf);
		}
		{  // the GPU (SMS_GX_ZONES=1 starts its timer)
			static uint64_t lastGpuBusy = 0;
			static uint32_t lastGpuScenes = 0;
			uint64_t busyTotal = 0, longest = 0;
			uint32_t scenesTotal = 0;
			gpuPoll(&busyTotal, &scenesTotal, &longest);
			const uint64_t busy = busyTotal - lastGpuBusy;
			const uint32_t scenes = scenesTotal - lastGpuScenes;
			lastGpuBusy = busyTotal;
			lastGpuScenes = scenesTotal;
			if (scenes)
				say(1,
				        "[vita] GPU per frame: busy %.1f ms after the scenes were sent, %.1f scenes, longest "
				        "scene %.1f ms\n",
				        busy / 1000.0 / nf, (double)scenes / nf, longest / 1000.0);
			uint64_t wus[5];
			uint32_t wn[5];
			vglSmsGxmWaits(wus, wn);
			if (scenes)
				say(2,
				        "[vita] GXM calls per frame: begin scene (screen) %.1f ms (x%.1f), begin scene (texture) %.1f ms "
				        "(x%.1f), end scene %.1f ms (x%.1f), display queue %.1f ms (x%.1f), swap GC hand-off %.1f ms\n",
				        wus[0] / 1000.0 / nf, (double)wn[0] / nf, wus[1] / 1000.0 / nf, (double)wn[1] / nf,
				        wus[2] / 1000.0 / nf, (double)wn[2] / nf, wus[3] / 1000.0 / nf, (double)wn[3] / nf,
				        wus[4] / 1000.0 / nf);
		}
		// SMS_GX_ZONES=1: the graphics layer's zones, per displayed frame
		{
			const char* zn[64];
			double zs[64];
			unsigned zc[64];
			double zj[64] = {};
			unsigned zjc[64] = {};
			GXPC_GetZonesJ3D(zj);
			GXPC_GetZonesJ3DCalls(zjc);
			const int nz = GXPC_GetZones(zn, zs, zc, 64);
			if (nz > 0) {
				char zl[3000];
				double zsum = 0;
				for (int i = 0; i < nz; i++)
					zsum += zs[i];
				const double gxMs = 1000.0 * gxSec / nf;
				int zu = snprintf(zl, sizeof zl, "[vita] zones per frame (gx %.1f ms, outside the zones %.1f):", gxMs,
				                  gxMs - zsum * 1000.0 / nf);
				for (int i = 0; i < nz && zu < (int)sizeof zl; i++) {
					if (zs[i] > 0)
						zu += snprintf(zl + zu, sizeof zl - zu, " %s %.1f ms (x%.0f)", zn[i], zs[i] * 1000.0 / nf,
						               (double)zc[i] / nf);
					else if (zc[i])
						zu += snprintf(zl + zu, sizeof zl - zu, " %s x%.0f", zn[i], (double)zc[i] / nf);
				}
				say(2, "%s\n", zl);
				// the same zones while J3D's packets were drawn (J3DDrawBuffer::draw)
				int ju = snprintf(zl, sizeof zl, "[vita] zones per frame inside J3D:");
				for (int i = 0; i < nz && ju < (int)sizeof zl; i++)
					if (zj[i] > 0)
						ju += snprintf(zl + ju, sizeof zl - ju, " %s %.1f ms (x%.0f)", zn[i], zj[i] * 1000.0 / nf,
						               (double)zjc[i] / nf);
					else if (zjc[i])
						ju += snprintf(zl + ju, sizeof zl - ju, " %s x%.0f", zn[i], (double)zjc[i] / nf);
				say(2, "%s\n", zl);
			}
		}
		{  // the game's threads (the emulated OS): who ran how long, and the hand-overs
			void* tf[32];
			unsigned long long tus[32], hus = 0;
			unsigned tn[32], hn = 0;
			const int nt = port_os_thread_times(tf, tus, tn, 32, &hus, &hn);
			if (nt > 0 && hn) {
				char tl[1400];
				int tu = snprintf(tl, sizeof tl,
				                  "[vita] game threads per frame (entry functions; sms_vita_prof_now at %p): hand-overs "
				                  "x%.0f, %.1f ms until the next thread ran;",
				                  (void*)&sms_vita_prof_now, (double)hn / nf, hus / 1000.0 / nf);
				for (int i = 0; i < nt && tu < (int)sizeof tl; i++)
					if (tus[i] >= 50 * nf || tn[i] >= nf)
						tu += snprintf(tl + tu, sizeof tl - tu, " %p %.1f ms x%.0f;", tf[i], tus[i] / 1000.0 / nf,
						               (double)tn[i] / nf);
				say(2, "%s\n", tl);
			}
		}
		if (sms_vita_census_on()) {  // the J3D census, per frame
			auto take = [](std::atomic<uint32_t>& a) { return double(a.exchange(0, std::memory_order_relaxed)); };
			const double mat = take(g_cMat), s1 = take(g_cStages[1]), s2 = take(g_cStages[2]), s3 = take(g_cStages[3]),
			             s4 = take(g_cStages[4]) + take(g_cStages[0]), t0 = take(g_cTexGens[0]), t1 = take(g_cTexGens[1]),
			             t2 = take(g_cTexGens[2]), t3 = take(g_cTexGens[3]), dl = take(g_cMatDl), dls = take(g_cMatDlSame),
			             sh = take(g_cShapes), cpu = take(g_cCpuSkin), rg = take(g_cRigid), mg = take(g_cMulti),
			             rb = take(g_cRigidBytes), mb = take(g_cMultiBytes);
			say(2,
			        "[vita] J3D census per frame: materials %.0f (TEV stages 1:%.0f 2:%.0f 3:%.0f 4+:%.0f; tex coords "
			        "0:%.0f 1:%.0f 2:%.0f 3+:%.0f), material lists rebuilt %.0f (the same as last %.0f); shapes %.0f "
			        "(CPU-skinned %.0f): rigid groups %.0f (%.0f KiB of lists), multi-matrix groups %.0f (%.0f KiB)\n",
			        mat / nf, s1 / nf, s2 / nf, s3 / nf, s4 / nf, t0 / nf, t1 / nf, t2 / nf, t3 / nf, dl / nf, dls / nf,
			        sh / nf, cpu / nf, rg / nf, rb / 1024.0 / nf, mg / nf, mb / 1024.0 / nf);
		}
		if (sms_vita_census_on()) {  // the textures cached so far, by GX format
			char tl[600];
			if (GXPC_TextureCensus(tl, sizeof tl) > 0)
				say(2, "[vita] textures by format (count, game bytes):%s\n", tl);
		}
		{  // the sound: gaps in the output, and the longest wait for its turn
			void *wf = nullptr, *wa = nullptr, *wb = nullptr;
			const unsigned long long wmax = port_os_irq_wait_max(&wf, &wa, &wb);
			unsigned dryMs = 0, dryLongest = 0;
			const unsigned dry = port_audio_dry_stats(&dryMs, &dryLongest);
			say(2,
			        "[vita] sound: ran dry x%u (%u ms in all, longest %u ms); longest wait for an interrupt %.1f ms "
			        "(thread %p running, from %p to %p)\n",
			        dry, dryMs, dryLongest, wmax / 1000.0, wf, wa, wb);
		}
		{  // the object timers' busiest classes (SMS_GX_ZONES=1)
			static ObjStat snap[kObjSlots];
			memcpy(snap, g_obj, sizeof snap);
			g_objReset.store(1);
			int idx[24], n = 0;
			for (int k = 0; k < 24; k++) {
				int best = -1;
				for (int i = 0; i < kObjSlots; i++) {
					if (!snap[i].vt || !snap[i].calls)
						continue;
					bool used = false;
					for (int j = 0; j < n; j++)
						used |= idx[j] == i;
					if (!used && (best < 0 || snap[i].self > snap[best].self))
						best = i;
				}
				if (best < 0 || snap[best].self < 100 * nf)  // under 0.1 ms a frame
					break;
				idx[n++] = best;
			}
			if (n) {
				char ol[1600];
				int ou = snprintf(ol, sizeof ol, "[vita] objects per frame (sms_vita_prof_now at %p):",
				                  (void*)&sms_vita_prof_now);
				for (int j = 0; j < n && ou < (int)sizeof ol; j++)
					ou += snprintf(ol + ou, sizeof ol - ou, " %p %.1f ms (sound %.1f) x%.0f;", snap[idx[j]].vt,
					               snap[idx[j]].self / 1000.0 / nf, snap[idx[j]].irq / 1000.0 / nf,
					               (double)snap[idx[j]].calls / nf);
				say(2, "%s\n", ol);
			}
		}
		last = now;
		commit_log();
		lastFrames = frames;
	}
	return 0;
}

} // namespace

extern "C" unsigned long long sms_vita_prof_now(void) { return sceKernelGetProcessTimeWide(); }
// A count only (a stage with no time): calls += n.
// (each picture shown: vita_gl.cpp)
extern "C" void sms_vita_frame_mark(void)
{
	static uint64_t last = 0;
	const uint64_t now = sceKernelGetProcessTimeWide();
	const uint32_t d = last ? uint32_t(now - last) : 0;
	last = now;
	g_fr.fetch_add(1, std::memory_order_relaxed);
	if (d > 35000)
		g_fr35.fetch_add(1, std::memory_order_relaxed);
	if (d > 50000)
		g_fr50.fetch_add(1, std::memory_order_relaxed);
	if (d > g_frMax.load(std::memory_order_relaxed))
		g_frMax.store(d, std::memory_order_relaxed);
}
extern "C" float sms_vita_study_report(const char* label, int detail)
{
	static uint64_t since = 0;
	static uint32_t from = 0;
	const uint64_t now = sceKernelGetProcessTimeWide();
	const uint32_t f = GXPC_FrameCount();
	const float fps = since && now > since ? float((f - from) * 1e6 / double(now - since)) : 0.0f;
	since = now;
	from = f;
	snprintf(g_label, sizeof g_label, "%s", label);
	sceKernelSignalSema(g_ask, 1);
	static const int always = detailOn();
	vglSmsGpuTimer(1);
	if (!always) {
		g_detail = detail ? 1 : 0;
		GXPC_SetZones(g_detail);
	}
	return fps;
}
extern "C" void sms_vita_stay_awake(void) { sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT); }
extern "C" void sms_vita_prof_count(int stage, unsigned n)
{
	if (stage >= 0 && stage < kStageCount)
		g_stageCalls[stage].fetch_add(n, std::memory_order_relaxed);
}
// The "(irq turns)" total so far (only counted with SMS_GX_ZONES=1), and a
// stage's time without the sound's turns inside it (decomp patch 9C).
extern "C" unsigned long long sms_vita_prof_irq(void) { return g_irqTotal.load(std::memory_order_relaxed); }
extern "C" void sms_vita_prof_add_net(int stage, unsigned long long since, unsigned long long irqSince)
{
	if (stage >= 0 && stage < kStageCount) {
		const uint64_t d = sceKernelGetProcessTimeWide() - since, irq = g_irqTotal.load(std::memory_order_relaxed) - irqSince;
		g_stage[stage].fetch_add(d > irq ? d - irq : 0, std::memory_order_relaxed);
		g_stageCalls[stage].fetch_add(1, std::memory_order_relaxed);
	}
}
extern "C" void sms_vita_prof_add(int stage, unsigned long long since)
{
	if (stage >= 0 && stage < kStageCount) {
		const uint64_t d = sceKernelGetProcessTimeWide() - since;
		g_stage[stage].fetch_add(d, std::memory_order_relaxed);
		g_stageCalls[stage].fetch_add(1, std::memory_order_relaxed);
		if (stage == 19)
			g_irqTotal.fetch_add(d, std::memory_order_relaxed);
		if (stage == kSwapStage)
			g_swapTotal.fetch_add(d, std::memory_order_relaxed);
	}
}

// Object timers (with SMS_GX_ZONES=1; decomp-patches zzzzzzzz-vita-97):
// JDrama::TViewObj::testPerform reports each object's perform. Each object's
// own time (the objects it performs in turn are their own) is added up by
// its class (its vtable's address), with the part of it spent in the sound's
// interrupt turns apart. Only the game's thread (the first one to call).
namespace {
uint32_t objThreadKey()
{
	uint32_t v;
	__asm__ volatile("mrc p15, 0, %0, c13, c0, 3" : "=r"(v));
	return v;
}
int objOn()
{
	return detailOn();
}
uint32_t g_objKey = 0;
ObjFrame g_objStack[64];
int g_objDepth = 0;
ObjStat* objSlot(const void* vt)
{
	uint32_t h = ((uint32_t)(uintptr_t)vt * 2654435761u) >> 22;  // 1024 slots
	for (int i = 0; i < kObjSlots; i++, h = (h + 1) & (kObjSlots - 1)) {
		if (g_obj[h].vt == vt)
			return &g_obj[h];
		if (!g_obj[h].vt) {
			g_obj[h].vt = vt;
			return &g_obj[h];
		}
	}
	return nullptr;
}
void objAccrue(const ObjFrame& f, uint64_t now, uint64_t irq)
{
	if (ObjStat* st = objSlot(f.vt)) {
		st->self += now - f.seg;
		st->irq += irq - f.irqSeg;
	}
}
} // namespace

extern "C" int sms_vita_obj_begin(const void* obj)
{
	if (!objOn() || !obj)
		return 0;
	const uint32_t key = objThreadKey();
	if (!g_objKey)
		g_objKey = key;
	if (key != g_objKey || g_objDepth >= 64)
		return 0;
	if (g_objDepth == 0 && g_objReset.exchange(0)) {
		memset(g_obj, 0, sizeof g_obj);
	}
	const uint64_t now = sceKernelGetProcessTimeWide(), irq = g_irqTotal.load(std::memory_order_relaxed);
	if (g_objDepth > 0)
		objAccrue(g_objStack[g_objDepth - 1], now, irq);
	ObjFrame& f = g_objStack[g_objDepth++];
	f.vt = *(const void* const*)obj;
	f.seg = now;
	f.irqSeg = irq;
	if (ObjStat* st = objSlot(f.vt))
		st->calls++;
	return 1;
}
extern "C" int sms_vita_obj_irq;  // vita_menu.cpp: SOUND CHECKS IN OBJECTS
extern "C" void port_irq_check(void);  // sms-port os_thread.cpp

static void objAccrueEnd(int token);
extern "C" void sms_vita_obj_end(int token)
{
	objAccrueEnd(token);
	// an interrupt check point after each object's perform: the sound's turns
	// otherwise wait through the game's logic, which makes no GX calls
	if (sms_vita_obj_irq)
		port_irq_check();
}

static void objAccrueEnd(int token)
{
	if (!token || g_objDepth <= 0)
		return;
	const uint64_t now = sceKernelGetProcessTimeWide(), irq = g_irqTotal.load(std::memory_order_relaxed);
	objAccrue(g_objStack[--g_objDepth], now, irq);
	if (g_objDepth > 0) {
		g_objStack[g_objDepth - 1].seg = now;
		g_objStack[g_objDepth - 1].irqSeg = irq;
	}
}

extern "C" int __real_pthread_create(pthread_t* th, const pthread_attr_t* attr, void* (*fn)(void*), void* arg);
extern "C" int __wrap_pthread_create(pthread_t* th, const pthread_attr_t* attr, void* (*fn)(void*), void* arg)
{
	Start* s = (Start*)malloc(sizeof(Start));
	if (!s)
		return __real_pthread_create(th, attr, fn, arg);
	s->fn = fn;
	s->arg = arg;
	s->index = g_started.fetch_add(1) + 1;
	// Threads made without attributes (std::thread: the GL thread, which
	// compiles shaders) get 1 MiB of stack, not the small default.
	pthread_attr_t big;
	if (!attr) {
		pthread_attr_init(&big);
		pthread_attr_setstacksize(&big, 1u << 20);
		attr = &big;
	}
	const int r = __real_pthread_create(th, attr, trampoline, s);
	if (attr == &big)
		pthread_attr_destroy(&big);
	if (r != 0)
		free(s);
	return r;
}

// RESOLUTION AUTO (testing menu): every half second, from the GPU's busy
// time per frame (vitaGL's GPU timer), the render thread's, and the frame
// time, steps the internal resolution between 100%, 87% and 75%. Down when
// the GPU is clearly what holds the frame back (longer than the render
// thread by 4 ms, most of the frame, below 28 fps) twice running; up when
// the GPU's time predicted at the step above (a quarter of it fixed, the rest
// with the pixel count) would still leave it shorter than the render thread
// or the frame, four times running. At most one step per 2 s; the change is
// applied between frames (gx_render.cpp's applyScaleRequest).
// RESOLUTION AUTO: 100, 87 or 75%, by how long the frames wait in the swap
// for the GPU ("(swap)": vglSwapBuffers; ~0 when the CPU threads are the
// limit, ~11 ms at Delfino's statue at 100% where the GPU is). Down a step
// when the wait is over 4 ms a frame in two readings of 2 s; up again when it
// stayed under 0.5 ms long enough: 15 s at first, doubled (up to 128 s) each
// time a step up had to come back down within 12 s, back to 15 s once a step
// up has held 30 s. A lower resolution never helped where the game's thread is the
// limit (Gelato: 75 and 50% as slow as 100%).
int autores_thread(SceSize, void*)
{
	static const int kSteps[] = {100, 87, 75, 62};  // 62: the heaviest scenes (Bowser's bath: ~13 fps at 75%)
	const int nSteps = 4;
	int step = 0, down = 0, slices = 0;
	bool was = false;
	uint64_t lastChange = 0, lastUp = 0, quietSince = 0, cooldown = 15000000;
	uint64_t winSwap = 0, lastSwap = 0;
	uint32_t winFrames = 0, lastFrames = 0;
	// The waits for the GL thread (DRAW THREAD): the GPU's limit shows there
	// too (Hotel Delfino: ~35 ms a frame there, none in the swap, 12-15 fps at
	// 100% and 16-19 at 87%), but so does a GL thread busy on the CPU, where a
	// lower resolution does nothing. A step down taken for them is checked:
	// unless the frame rate rose, it is undone and they are not used for 60 s.
	double winGl = 0, lastGl = GXPC_GlThreadWaitSeconds();
	int probe = 0;           // readings left before a step down for the GL waits is checked
	double probeFps = 0;     // the frame rate before it
	uint64_t glBlockedUntil = 0;
	for (;;) {
		sceKernelDelayThread(500 * 1000);
		const bool on = sms_vita_autores != 0;
		const uint64_t now = sceKernelGetProcessTimeWide();
		const uint32_t frames = GXPC_FrameCount();
		// the swap's waits and the other waits for the GPU (pixel counts:
		// Hotel Delfino's electric goop waited there, not in the swap)
		const uint64_t swap = g_swapTotal.load(std::memory_order_relaxed) + uint64_t(GXPC_GpuWaitSeconds() * 1e6);
		const double gl = GXPC_GlThreadWaitSeconds();
		winSwap += swap - lastSwap;
		winFrames += frames - lastFrames;
		winGl += gl - lastGl;
		lastSwap = swap;
		lastFrames = frames;
		lastGl = gl;
		if (!on) {
			was = false;
			step = 0;
			winSwap = winFrames = 0;
			winGl = 0;
			probe = 0;
			slices = 0;
			continue;
		}
		if (!was) {  // just turned on: 100%
			was = true;
			step = 0;
			down = 0;
			cooldown = 15000000;
			quietSince = now;
			winSwap = winFrames = 0;
			winGl = 0;
			probe = 0;
			slices = 0;
			continue;
		}
		if (++slices < 4)  // a reading every 2 s
			continue;
		slices = 0;
		const uint32_t nf = winFrames;
		const double swapMs = nf ? winSwap / 1000.0 / nf : 0;
		const double glMs = nf ? winGl * 1000.0 / nf : 0;
		const double fps = nf / 2.0;
		winSwap = winFrames = 0;
		winGl = 0;
		if (nf < 8) {  // loading, paused: no reading
			quietSince = now;
			probe = 0;
			continue;
		}
		if (probe && --probe == 0 && fps < probeFps * 1.05 && step > 0) {
			// the step down for the GL thread's waits gained nothing: undone
			step--;
			glBlockedUntil = now + 60000000;
			lastChange = now;
			quietSince = now;
			down = 0;
			GXPC_SetScale(kSteps[step] / 100.0f);
			fprintf(stderr, "[vita] auto resolution: %d%% (the step down gained nothing: %.1f -> %.1f fps)\n",
			        kSteps[step], probeFps, fps);
			continue;
		}
		const bool glCounts = now >= glBlockedUntil;
		const double waitMs = swapMs + (glCounts ? glMs : 0);
		if (swapMs >= 0.5 || (glCounts && glMs >= 2.0))  // quiet: (almost) no waits
			quietSince = now;
		down = waitMs > 4.0 ? down + 1 : 0;
		if (lastUp && now - lastUp > 30000000) {
			cooldown = 15000000;  // the last step up held
			lastUp = 0;
		}
		int to = step;
		if (down >= 2 && step + 1 < nSteps)
			to = step + 1;
		else if (step > 0 && now - quietSince >= cooldown && now - lastChange >= cooldown)
			to = step - 1;
		if (to == step)
			continue;
		if (to > step && lastUp) {
			if (now - lastUp < 12000000 && cooldown < 128000000)
				cooldown *= 2;  // the step up did not hold
			lastUp = 0;         // (only a step up that holds resets the wait)
		}
		if (to < step)
			lastUp = now;
		if (to > step && swapMs <= 4.0) {  // down for the GL thread's waits: checked two readings later
			probe = 2;
			probeFps = fps;
		} else {
			probe = 0;
		}
		step = to;
		down = 0;
		lastChange = now;
		quietSince = now;
		GXPC_SetScale(kSteps[step] / 100.0f);
		fprintf(stderr, "[vita] auto resolution: %d%% (waits a frame: in the swap and for the GPU %.1f ms, for the GL thread %.1f ms; "
		        "next step up after %.0f s quiet)\n",
		        kSteps[step], swapMs, glMs, cooldown / 1e6);
	}
	return 0;
}

// After vita_main.cpp's start-up (which opens the log).
__attribute__((constructor(102))) static void start_report(void)
{
	register_thread(sceKernelGetThreadId(), "Main");
	// (priority 70, above the game's threads, the mixer's 65 aside: it must still
	// run when they spin, to write the hang report)
	g_ask = sceKernelCreateSema("sms_study", 0, 0, 8, NULL);
	const SceUID th = sceKernelCreateThread("sms_perf", report_thread, 70, 0x4000, 0, 0, NULL);
	if (th >= 0)
		sceKernelStartThread(th, 0, NULL);
	const SceUID ar = sceKernelCreateThread("sms_autores", autores_thread, 0x10000100, 0x2000, 0, 0, NULL);
	if (ar >= 0)
		sceKernelStartThread(ar, 0, NULL);
}
