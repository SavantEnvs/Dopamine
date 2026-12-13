/* Force-included (-include) into every Darwin-source compile of the mayhem harness build. */
#ifndef MAYHEM_SHIM_DARWIN_COMPAT_H
#define MAYHEM_SHIM_DARWIN_COMPAT_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <sys/types.h>
/* Darwin <sys/fcntl.h> F_ADDFILESIGS argument (used by libjailbreak's signatures.h). */
typedef struct fsignatures {
    off_t fs_file_start;
    void *fs_blob_start;
    size_t fs_blob_size;
    size_t fs_fsignatures_size;
    char fs_cdhash[20];
    int fs_hash_type;
} fsignatures_t;
#ifndef PAGE_SIZE
#define PAGE_SIZE 0x4000 /* arm64 iOS page size */
#endif
#ifndef PAGE_MASK
#define PAGE_MASK (PAGE_SIZE - 1)
#endif
#endif
