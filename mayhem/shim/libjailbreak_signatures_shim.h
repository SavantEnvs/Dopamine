/* Replaces the five libjailbreak headers signatures.c includes for its kernel-facing half
 * (trustcache.h, util.h, kernel.h, primitives.h, codesign.h). The harness build compiles only the
 * file-parsing half of signatures.c (everything before siginfo_resolve_superblob), which needs
 * nothing from them but is_cdhash_trustcached() and the signatures.h types. */
#ifndef MAYHEM_LIBJAILBREAK_SIGNATURES_SHIM_H
#define MAYHEM_LIBJAILBREAK_SIGNATURES_SHIM_H
#include <sys/types.h>
#include <dispatch/dispatch.h>
#include <choma/Host.h>
#include "signatures.h"
/* Provided by the harness: on device this asks the kernel trust cache. */
bool is_cdhash_trustcached(cdhash_t CDHash);
/* Defined in signatures.c but not declared in signatures.h. */
bool macho_is_mappable(MachO *macho);
bool csd_superblob_is_adhoc_signed(CS_DecodedSuperBlob *superblob);
#endif
