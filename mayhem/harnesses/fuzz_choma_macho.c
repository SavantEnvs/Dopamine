// Fuzz ChOma's Mach-O / FAT / code-signature parsers (BaseBin/ChOma), the library Dopamine's
// launchd hook uses to parse every binary it is asked to trust. The input is a whole file
// (thin Mach-O or FAT), parsed from memory the way ChOma's choma_cli inspects a binary.
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <choma/MemoryStream.h>
#include <choma/BufferedStream.h>
#include <choma/Fat.h>
#include <choma/MachO.h>
#include <choma/CSBlob.h>
#include <choma/CodeDirectory.h>

int LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc; (void)argv;
    // ChOma's *_print_content functions write to stdout; keep the fuzzer output readable.
    if (!freopen("/dev/null", "w", stdout)) return 0;
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    MemoryStream *stream = buffered_stream_init_from_buffer((void *)data, size, 0);
    if (!stream) return 0;
    Fat *fat = fat_init_from_memory_stream(stream);
    if (!fat) {
        memory_stream_free(stream);
        return 0;
    }

    fat_enumerate_slices(fat, ^(MachO *macho, bool *stop) {
        (void)stop;
        __block uint64_t acc = 0;
        macho_enumerate_load_commands(macho, ^(struct load_command lc, uint64_t off, void *cmd, bool *s) {
            (void)cmd; (void)s; acc += lc.cmd + off;
        });
        macho_enumerate_segments(macho, ^(struct segment_command_64 *seg, bool *s) {
            (void)s; acc += seg->vmaddr;
        });
        macho_enumerate_sections(macho, ^(struct section_64 *sect, struct segment_command_64 *seg, bool *s) {
            (void)seg; (void)s; acc += sect->addr;
        });
        macho_enumerate_symbols(macho, ^(const char *name, uint8_t type, uint64_t vmaddr, bool *s) {
            (void)s; acc += type + vmaddr + (name ? strlen(name) : 0);
        });
        macho_enumerate_dependencies(macho, ^(const char *path, uint32_t cmd, struct dylib *dylib, bool *s) {
            (void)dylib; (void)s; acc += cmd + (path ? strlen(path) : 0);
        });
        macho_enumerate_rpaths(macho, ^(const char *rpath, bool *s) {
            (void)s; acc += rpath ? strlen(rpath) : 0;
        });
        macho_enumerate_function_starts(macho, ^(uint64_t addr, bool *s) {
            (void)s; acc += addr;
        });
        (void)macho_is_encrypted(macho);

        CS_SuperBlob *superblob = macho_read_code_signature(macho);
        if (superblob) {
            CS_DecodedSuperBlob *decoded = csd_superblob_decode(superblob);
            if (decoded) {
                uint8_t cdhash[CS_CDHASH_LEN];
                int hashType = 0;
                csd_superblob_calculate_best_cdhash(decoded, cdhash, &hashType);
                CS_DecodedBlob *cd = csd_superblob_find_best_code_directory(decoded);
                if (cd) {
                    char *ident = csd_code_directory_copy_identifier(cd, NULL);
                    free(ident);
                    char *team = csd_code_directory_copy_team_id(cd, NULL);
                    free(team);
                }
                csd_superblob_print_content(decoded, macho, true, true);
                CS_SuperBlob *reencoded = csd_superblob_encode(decoded);
                free(reencoded);
                csd_superblob_free(decoded);
            }
            free(superblob);
        }
        if (acc == 0x4141414141414141ULL) fputs("", stderr);
    });

    fat_free(fat);
    return 0;
}
