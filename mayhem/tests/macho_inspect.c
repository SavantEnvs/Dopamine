// Known-answer tool for mayhem/test.sh: parses a Mach-O/FAT file with ChOma and Dopamine's
// signatures.c and prints a deterministic summary (per-slice header fields, load-command,
// segment and symbol counts, dependency list, best cdhash, and the untrusted cdhashes
// file_collect_untrusted_cdhashes() reports). test.sh diffs this against golden output.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <mach/machine.h>
#include <choma/MemoryStream.h>
#include <choma/FileStream.h>
#include <choma/Fat.h>
#include <choma/MachO.h>
#include <choma/CSBlob.h>
#include <choma/CodeDirectory.h>
#include "libjailbreak_signatures_shim.h"

bool is_cdhash_trustcached(cdhash_t CDHash) { (void)CDHash; return false; }
int host_get_cpu_information(cpu_type_t *cputype, cpu_subtype_t *cpusubtype) {
    *cputype = CPU_TYPE_ARM64;
    *cpusubtype = CPU_SUBTYPE_ARM64E;
    return 0;
}

static void hex(const uint8_t *p, size_t n) { for (size_t i = 0; i < n; i++) printf("%02x", p[i]); }

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s <macho>\n", argv[0]); return 2; }
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("open"); return 2; }
    MemoryStream *s = file_stream_init_from_file_descriptor(fd, 0, FILE_STREAM_SIZE_AUTO, 0);
    if (!s) { fprintf(stderr, "stream failed\n"); return 1; }
    Fat *fat = fat_init_from_memory_stream(s);
    if (!fat) { fprintf(stderr, "not a Mach-O/FAT\n"); return 1; }
    printf("slices %u\n", fat->slicesCount);
    fat_enumerate_slices(fat, ^(MachO *macho, bool *stop) {
        (void)stop;
        struct mach_header *h = macho_get_mach_header(macho);
        __block unsigned lcs = 0, segs = 0, syms = 0;
        macho_enumerate_load_commands(macho, ^(struct load_command lc, uint64_t o, void *c, bool *st) { (void)lc; (void)o; (void)c; (void)st; lcs++; });
        macho_enumerate_segments(macho, ^(struct segment_command_64 *seg, bool *st) { (void)st; segs++; printf("  segment %.16s vmsize=0x%llx\n", seg->segname, (unsigned long long)seg->vmsize); });
        macho_enumerate_symbols(macho, ^(const char *n, uint8_t t, uint64_t a, bool *st) { (void)n; (void)t; (void)a; (void)st; syms++; });
        printf("slice cputype=0x%x cpusubtype=0x%x filetype=%u ncmds=%u lcs=%u segs=%u syms=%u mappable=%d\n",
               (unsigned)h->cputype, (unsigned)h->cpusubtype, h->filetype, h->ncmds, lcs, segs, syms, macho_is_mappable(macho));
        macho_enumerate_dependencies(macho, ^(const char *p, uint32_t cmd, struct dylib *d, bool *st) { (void)d; (void)st; printf("  dep 0x%x %s\n", cmd, p); });
        CS_SuperBlob *sb = macho_read_code_signature(macho);
        if (sb) {
            CS_DecodedSuperBlob *dsb = csd_superblob_decode(sb);
            if (dsb) {
                uint8_t cdhash[CS_CDHASH_LEN];
                int type = 0;
                if (csd_superblob_calculate_best_cdhash(dsb, cdhash, &type) == 0) {
                    printf("  cdhash type=%d ", type); hex(cdhash, sizeof cdhash); printf("\n");
                }
                CS_DecodedBlob *cd = csd_superblob_find_best_code_directory(dsb);
                if (cd) {
                    char *id = csd_code_directory_copy_identifier(cd, NULL);
                    printf("  identifier %s adhoc=%d\n", id ? id : "(none)", csd_superblob_is_adhoc_signed(dsb));
                    free(id);
                }
                csd_superblob_free(dsb);
            }
            free(sb);
        } else {
            printf("  unsigned\n");
        }
    });
    fat_free(fat);

    cdhash_t *cdhashes = NULL;
    uint32_t n = 0;
    file_collect_untrusted_cdhashes(fd, &cdhashes, &n);
    printf("untrusted %u\n", n);
    for (uint32_t i = 0; i < n; i++) { printf("  "); hex(cdhashes[i], sizeof(cdhash_t)); printf("\n"); }
    free(cdhashes);
    close(fd);
    return 0;
}
