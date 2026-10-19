/* sys/mman.h for the PS Vita: anonymous mappings only, from the heap
 * (vita/src/posix_shims.cpp). Fixed addresses are not available, so a
 * request for one fails and the port falls back to a heap block. */
#ifndef SMS_VITA_SYS_MMAN_H
#define SMS_VITA_SYS_MMAN_H
#include <stddef.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 0x01
#define MAP_PRIVATE 0x02
#define MAP_FIXED 0x10
#define MAP_ANONYMOUS 0x20
#define MAP_ANON MAP_ANONYMOUS
#define MAP_NORESERVE 0x4000
#define MAP_FIXED_NOREPLACE 0x100000
#define MAP_FAILED ((void*)-1)
#define MADV_NORMAL 0
#define MADV_DONTNEED 4
void* mmap(void* addr, size_t length, int prot, int flags, int fd, off_t offset);
int munmap(void* addr, size_t length);
int mprotect(void* addr, size_t length, int prot);
int madvise(void* addr, size_t length, int advice);
#ifdef __cplusplus
}
#endif
#endif
