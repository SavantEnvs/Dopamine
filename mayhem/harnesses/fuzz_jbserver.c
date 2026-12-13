// Fuzz Dopamine's jbserver XPC dispatch (BaseBin/libjailbreak/src/jbserver.c) as launchd runs it
// for every message any process sends: jbserver_received_xpc_message(&gGlobalServer, msg) with the
// real server (launchdhook/src/jbserver/jbserver_global.c) and the real per-domain action tables
// (jbdomain_*.c, extracted verbatim by build.sh). The jbsettings handlers (jbsettings.c) are real;
// every other handler drives kernel primitives / process state and is a stub returning -1, and the
// domains' permission handlers (audit-token / code-signing checks) allow, so any action reachable
// by a privileged client is reachable here.
//
// Input encoding -> one XPC dictionary:
//   byte 0: "jb-domain" (uint64), byte 1: "action" (uint64), then records until the input ends:
//   (an input shorter than 2 bytes leaves the missing key(s) out, so the dispatch's own
//   missing-domain / missing-action handling is exercised too)
//   [type][keylen][key bytes][value], type % 8: 0 bool(1) 1 uint64(8) 2 int64(8) 3 string(len8+bytes)
//   4 data(len8+bytes) 5 double(8) 6 empty dictionary 7 empty array. A later record with the same
//   key replaces the earlier one (also for jb-domain/action).
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <xpc/xpc.h>
#include <libjailbreak/jbserver.h>
#include <libjailbreak/info.h>

struct system_info gSystemInfo;
extern xpc_object_t mayhem_last_reply;

typedef struct { const uint8_t *p; size_t n; } rd_t;
static int rd(rd_t *r, void *out, size_t k) {
    if (r->n < k) return -1;
    memcpy(out, r->p, k); r->p += k; r->n -= k; return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    // Process-global server state an input can change: reset per input.
    memset(&gSystemInfo, 0, sizeof(gSystemInfo));
    gSystemInfo.jailbreakSettings.jetsamMultiplier = 1.0;

    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    if (size >= 1) xpc_dictionary_set_uint64(msg, "jb-domain", data[0]);
    if (size >= 2) xpc_dictionary_set_uint64(msg, "action", data[1]);
    rd_t r = { data + (size < 2 ? size : 2), size < 2 ? 0 : size - 2 };
    while (r.n >= 2) {
        uint8_t type, klen;
        rd(&r, &type, 1); rd(&r, &klen, 1);
        char key[256];
        if (rd(&r, key, klen)) break;
        key[klen] = 0;
        xpc_object_t v = NULL;
        switch (type % 8) {
            case 0: { uint8_t b; if (rd(&r, &b, 1)) goto done; v = xpc_bool_create(b & 1); break; }
            case 1: { uint64_t u; if (rd(&r, &u, 8)) goto done; v = xpc_uint64_create(u); break; }
            case 2: { int64_t i; if (rd(&r, &i, 8)) goto done; v = xpc_int64_create(i); break; }
            case 3: { uint8_t l; char s[256]; if (rd(&r, &l, 1) || rd(&r, s, l)) goto done; s[l] = 0; v = xpc_string_create(s); break; }
            case 4: { uint8_t l; uint8_t b[256]; if (rd(&r, &l, 1) || rd(&r, b, l)) goto done; v = xpc_data_create(b, l); break; }
            case 5: { double d; if (rd(&r, &d, 8)) goto done; v = xpc_double_create(d); break; }
            case 6: v = xpc_dictionary_create(NULL, NULL, 0); break;
            case 7: v = xpc_array_create(NULL, 0); break;
        }
        xpc_dictionary_set_value(msg, key, v);
        xpc_release(v);
    }
done:
    jbserver_received_xpc_message(&gGlobalServer, msg);
    xpc_release(msg);
    if (mayhem_last_reply) { xpc_release(mayhem_last_reply); mayhem_last_reply = NULL; }
    return 0;
}
