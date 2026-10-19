/* execinfo.h for the PS Vita (vita/src/posix_shims.cpp): no unwinder, so
 * backtrace() reports nothing; the Vita's own crash dumps cover crashes. */
#ifndef SMS_VITA_EXECINFO_H
#define SMS_VITA_EXECINFO_H
#ifdef __cplusplus
extern "C" {
#endif
int backtrace(void** frames, int capacity);
char** backtrace_symbols(void* const* frames, int count);
void backtrace_symbols_fd(void* const* frames, int count, int fd);
#ifdef __cplusplus
}
#endif
#endif
