// The log on the memory card, ux0:data/sms/sms.log. stdout and stderr are both written here.
//
// A file's new size is only recorded when it is closed, so the log is closed and opened again every few seconds
// (log_commit): if the Vita has to be switched off, at worst the last seconds are lost. That was done with freopen on
// stdout and stderr, while other threads were printing: one of them could find its descriptor closed, and the program
// ended in _lseek_r. Now the two streams keep their descriptors and only hand their text to log_write, which has the
// file to itself.
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>

#define LOG_FILE "ux0:data/sms/sms.log"

namespace {
SceUID g_file = -1, g_lock = -1;

_READ_WRITE_RETURN_TYPE log_write(struct _reent*, void*, const char* text, _READ_WRITE_BUFSIZE_TYPE n)
{
	sceKernelLockMutex(g_lock, 1, NULL);
	if (g_file >= 0)
		sceIoWrite(g_file, text, n);
	sceKernelUnlockMutex(g_lock, 1);
	return n; // (a full card does not stop the game)
}

void take(FILE* f)
{
	fflush(f);
	setvbuf(f, NULL, _IONBF, 0);
	f->_write = log_write;
}
} // namespace

// once, before there are other threads: a new log
extern "C" void log_open(void)
{
	g_lock = sceKernelCreateMutex("sms_log", 0, 0, NULL);
	g_file = sceIoOpen(LOG_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
	take(stdout);
	take(stderr);
}

extern "C" void log_commit(void)
{
	sceKernelLockMutex(g_lock, 1, NULL);
	if (g_file >= 0)
		sceIoClose(g_file);
	g_file = sceIoOpen(LOG_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
	sceKernelUnlockMutex(g_lock, 1);
}
