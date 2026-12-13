// Known-answer tool for mayhem/test.sh: sends jbserver XPC messages through the real dispatch
// (jbserver_received_xpc_message + the real domain tables, as fuzz_jbserver builds them) and prints
// the reply's "result" and the resulting jailbreak settings, one line per message.
#include <stdio.h>
#include <string.h>
#include <xpc/xpc.h>
#include <libjailbreak/jbserver.h>
#include <libjailbreak/info.h>

struct system_info gSystemInfo;
extern xpc_object_t mayhem_last_reply;

static void send(const char *label, uint64_t domain, uint64_t action, const char *key, xpc_object_t value) {
    xpc_object_t msg = xpc_dictionary_create(NULL, NULL, 0);
    xpc_dictionary_set_uint64(msg, "jb-domain", domain);
    xpc_dictionary_set_uint64(msg, "action", action);
    if (key) xpc_dictionary_set_string(msg, "key", key);
    if (value) { xpc_dictionary_set_value(msg, "value", value); xpc_release(value); }
    int ret = jbserver_received_xpc_message(&gGlobalServer, msg);
    long long result = mayhem_last_reply ? (long long)xpc_dictionary_get_int64(mayhem_last_reply, "result") : 999;
    printf("%s ret=%d result=%lld markAppsAsDebugged=%d jetsamMultiplier=%.2f\n", label, ret, result,
           gSystemInfo.jailbreakSettings.markAppsAsDebugged, gSystemInfo.jailbreakSettings.jetsamMultiplier);
    if (mayhem_last_reply) { xpc_release(mayhem_last_reply); mayhem_last_reply = NULL; }
    xpc_release(msg);
}

int main(void) {
    gSystemInfo.jailbreakSettings.jetsamMultiplier = 1.0;
    // Platform domain (2), action 3 = JBS_PLATFORM_JBSETTINGS_SET.
    send("set-debugged", 2, 3, "markAppsAsDebugged", xpc_bool_create(true));
    send("set-jetsam", 2, 3, "jetsamMultiplier", xpc_double_create(2.5));
    send("set-jetsam-wrongtype", 2, 3, "jetsamMultiplier", xpc_bool_create(true));
    send("set-unknown-key", 2, 3, "nope", xpc_bool_create(false));
    send("set-debugged-off", 2, 3, "markAppsAsDebugged", xpc_bool_create(false));
    // Malformed / out-of-range routing is rejected before any handler runs.
    send("bad-domain", 0, 3, "markAppsAsDebugged", xpc_bool_create(true));
    send("missing-domain", 9, 3, "markAppsAsDebugged", xpc_bool_create(true));
    send("bad-action", 2, 0, "markAppsAsDebugged", xpc_bool_create(true));
    send("missing-action", 2, 99, "markAppsAsDebugged", xpc_bool_create(true));
    return 0;
}
