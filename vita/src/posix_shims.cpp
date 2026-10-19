// POSIX pieces the PC port uses that newlib on the PS Vita lacks.
// After sms-switch's switch/src/posix_shims.cpp (MIT licence).
//
// Functions newlib might also provide are weak, so a real one always wins.
#include <dlfcn.h>
#include <execinfo.h>
#include <sys/mman.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h> // after stdlib.h: newlib's declarations then agree
#include <unistd.h>

// --- dlfcn: the SDL functions the port looks up by name --------------------
// No SDL in this build yet: every lookup fails, and the port falls back
// (audio paced by a timer with no output; scripted input set directly).
namespace {
const char* g_dlerror;
char g_self;
} // namespace

extern "C" void* dlopen(const char*, int) { return &g_self; }
extern "C" int dlclose(void*) { return 0; }
extern "C" void* dlsym(void*, const char*)
{
	g_dlerror = "symbol not available on the PS Vita";
	return NULL;
}
extern "C" char* dlerror(void)
{
	const char* e = g_dlerror;
	g_dlerror = NULL;
	return (char*)e;
}
extern "C" int dladdr(const void*, Dl_info*) { return 0; }

// --- execinfo: no unwinder; the Vita's crash dumps cover crashes ------------
extern "C" int backtrace(void**, int) { return 0; }
extern "C" char** backtrace_symbols(void* const*, int) { return NULL; }
extern "C" void backtrace_symbols_fd(void* const*, int, int) {}

// --- mmap: anonymous memory from the heap, no fixed addresses ---------------
extern "C" void* mmap(void* addr, size_t length, int prot, int flags, int fd, off_t offset)
{
	(void)prot;
	(void)offset;
	if (fd != -1 || !(flags & MAP_ANONYMOUS) || (addr && (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)))) {
		errno = ENOMEM;
		return MAP_FAILED;
	}
	void* p = memalign(4096, length);
	if (!p) {
		errno = ENOMEM;
		return MAP_FAILED;
	}
	memset(p, 0, length);
	return p;
}
extern "C" int munmap(void* addr, size_t) { free(addr); return 0; }
extern "C" int mprotect(void*, size_t, int) { return 0; }
extern "C" int madvise(void*, size_t, int) { return 0; }

// --- files and system information ---------------------------------------------
// pread: seek and read under one lock (the disc is read from several threads).
namespace {
pthread_mutex_t g_pread_lock = PTHREAD_MUTEX_INITIALIZER;
}
extern "C" __attribute__((weak)) ssize_t pread(int fd, void* buf, size_t count, off_t offset)
{
	pthread_mutex_lock(&g_pread_lock);
	ssize_t n = -1;
	off_t was = lseek(fd, 0, SEEK_CUR);
	if (was != (off_t)-1 && lseek(fd, offset, SEEK_SET) != (off_t)-1) {
		n = read(fd, buf, count);
		lseek(fd, was, SEEK_SET);
	}
	pthread_mutex_unlock(&g_pread_lock);
	return n;
}

extern "C" __attribute__((weak)) uid_t getuid(void) { return 0; }

// Possibly missing from newlib on the Vita (weak: a definition from the C
// library is not pulled in once these exist, so they must work on their own).
extern "C" __attribute__((weak)) ssize_t readlink(const char*, char*, size_t)
{
	errno = ENOSYS;
	return -1;
}
extern "C" __attribute__((weak)) long sysconf(int name)
{
	switch (name) {
	case _SC_PAGESIZE: return 4096;
	case _SC_NPROCESSORS_CONF: return 4;
	case _SC_NPROCESSORS_ONLN: return 3; // cores 0-2 run applications
	default: errno = EINVAL; return -1;
	}
}

// uname: newlib's sys/utsname.h declares it without C linkage.
#include <sys/utsname.h>
__attribute__((weak)) int uname(struct utsname* name)
{
	memset(name, 0, sizeof *name);
	strcpy(name->sysname, "PS Vita");
	strcpy(name->nodename, "vita");
	strcpy(name->release, "");
	strcpy(name->version, "VitaSDK");
	strcpy(name->machine, "armv7");
	return 0;
}
