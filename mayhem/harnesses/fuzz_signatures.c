// Fuzz Dopamine's own code-signature trust path (BaseBin/libjailbreak/src/signatures.c):
// file_collect_untrusted_cdhashes() is what launchd's jbserver runs on every binary it is
// asked to trust (systemwide_trust_file / spawn hooks), and file_collect_signatures() collects
// the superblobs it registers with the kernel. Input = the file the fd points at.
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <mach/machine.h>
#include "libjailbreak_signatures_shim.h"

// On device: the kernel trust cache. Nothing is trustcached here, so every adhoc-signed
// mappable slice is reported as untrusted (the full path is exercised).
bool is_cdhash_trustcached(cdhash_t CDHash) { (void)CDHash; return false; }

// On device: sysctl hw.cputype. Report an arm64e host so the arm64e ABI branches of
// macho_is_mappable() are reachable.
int host_get_cpu_information(cpu_type_t *cputype, cpu_subtype_t *cpusubtype) {
    *cputype = CPU_TYPE_ARM64;
    *cpusubtype = CPU_SUBTYPE_ARM64E;
    return 0;
}

static int g_fd = -1;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (g_fd < 0) {
        g_fd = memfd_create("fuzz_signatures", 0);
        if (g_fd < 0) abort();
    }
    // Reset the file to exactly this input.
    if (ftruncate(g_fd, 0) != 0) abort();
    size_t off = 0;
    while (off < size) {
        ssize_t w = pwrite(g_fd, data + off, size - off, (off_t)off);
        if (w <= 0) abort();
        off += (size_t)w;
    }
    lseek(g_fd, 0, SEEK_SET);

    cdhash_t *cdhashes = NULL;
    uint32_t cdhashCount = 0;
    file_collect_untrusted_cdhashes(g_fd, &cdhashes, &cdhashCount);
    free(cdhashes);

    struct siginfo *sigInfos = NULL;
    uint32_t sigInfoCount = 0;
    file_collect_signatures(g_fd, &sigInfos, &sigInfoCount);
    for (uint32_t i = 0; i < sigInfoCount; i++) {
        cdhash_t h;
        code_signature_calculate_adhoc_cdhash(sigInfos[i].signature.fs_blob_start, h);
        free(sigInfos[i].signature.fs_blob_start);
    }
    free(sigInfos);
    return 0;
}
