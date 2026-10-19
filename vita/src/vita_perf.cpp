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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>

extern "C" uint32_t GXPC_FrameCount(void);
// The graphics layer's own timers (sms-port platform/gx, gx_pc.h).
struct GXPCTimes {
	double gx, vertices, draws, textures, copies, peeks, gpuWait, present, swap, idle;
};
struct GXPCStats {
	uint32_t draws, vertices, shaderCompiles, textureUploads, efbCopies;
};
extern "C" void GXPC_GetTimes(GXPCTimes* out);
extern "C" void GXPC_SetDetailedTimers(int on);
extern "C" void GXPC_GetStats(GXPCStats* out);

namespace {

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

int report_thread(SceSize, void*)
{
	GXPC_SetDetailedTimers(1);
	uint64_t last = sceKernelGetProcessTimeWide();
	uint32_t lastFrames = GXPC_FrameCount();
	GXPCTimes lastT;
	GXPC_GetTimes(&lastT);
	GXPCStats lastS;
	GXPC_GetStats(&lastS);
	for (;;) {
		sceKernelDelayThread(5 * 1000 * 1000);
		const uint64_t now = sceKernelGetProcessTimeWide();
		const uint32_t frames = GXPC_FrameCount();
		const double seconds = (now - last) / 1e6;
		char line[768];
		int used = snprintf(line, sizeof line, "[vita] perf over %.1f s: %.2f frames/s;", seconds,
		                    seconds > 0 ? (frames - lastFrames) / seconds : 0.0);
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
		fprintf(stderr, "%s\n", line);
		// Where the game thread's time went inside the graphics layer, as a
		// share of the interval, and the work per frame.
		GXPCTimes t;
		GXPC_GetTimes(&t);
		GXPCStats st;
		GXPC_GetStats(&st);
		const double wall = seconds > 0 ? seconds : 1;
		const uint32_t nf = frames - lastFrames ? frames - lastFrames : 1;
		fprintf(stderr,
		        "[vita] gx %.0f%% (vertices %.0f%%, draws %.0f%%, textures %.0f%%, copies %.0f%%, peeks %.0f%%); "
		        "per frame: %u draws, %u vertices, %u texture uploads, %u shader compiles\n",
		        100 * (t.gx - lastT.gx) / wall, 100 * (t.vertices - lastT.vertices) / wall,
		        100 * (t.draws - lastT.draws) / wall, 100 * (t.textures - lastT.textures) / wall,
		        100 * (t.copies - lastT.copies) / wall, 100 * (t.peeks - lastT.peeks) / wall,
		        (st.draws - lastS.draws) / nf, (st.vertices - lastS.vertices) / nf,
		        (st.textureUploads - lastS.textureUploads) / nf, (st.shaderCompiles - lastS.shaderCompiles) / nf);
		lastT = t;
		lastS = st;
		last = now;
		lastFrames = frames;
	}
	return 0;
}

} // namespace

extern "C" int __real_pthread_create(pthread_t* th, const pthread_attr_t* attr, void* (*fn)(void*), void* arg);
extern "C" int __wrap_pthread_create(pthread_t* th, const pthread_attr_t* attr, void* (*fn)(void*), void* arg)
{
	Start* s = (Start*)malloc(sizeof(Start));
	if (!s)
		return __real_pthread_create(th, attr, fn, arg);
	s->fn = fn;
	s->arg = arg;
	s->index = g_started.fetch_add(1) + 1;
	const int r = __real_pthread_create(th, attr, trampoline, s);
	if (r != 0)
		free(s);
	return r;
}

// After vita_main.cpp's start-up (which opens the log).
__attribute__((constructor(102))) static void start_report(void)
{
	register_thread(sceKernelGetThreadId(), "Main");
	const SceUID th = sceKernelCreateThread("sms_perf", report_thread, 0x10000100, 0x4000, 0, 0, NULL);
	if (th >= 0)
		sceKernelStartThread(th, 0, NULL);
}
