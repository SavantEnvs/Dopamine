// Minimal, refcounted libxpc object model for the Linux harness build (see mayhem/shim/xpc/xpc.h).
// Dictionaries are small linked lists; unknown keys / wrong types return the libxpc defaults
// (NULL / 0 / false), as the real getters do.
#include <stdlib.h>
#include <string.h>
#include <xpc/xpc.h>
#include <xpc_private.h>

const struct mayhem_xpc_type _xpc_type_dictionary = {"dictionary"}, _xpc_type_bool = {"bool"},
    _xpc_type_uint64 = {"uint64"}, _xpc_type_int64 = {"int64"}, _xpc_type_string = {"string"},
    _xpc_type_data = {"data"}, _xpc_type_double = {"double"}, _xpc_type_array = {"array"};

struct entry { char *key; xpc_object_t value; struct entry *next; };
struct mayhem_xpc_object {
    xpc_type_t type;
    int refs;
    union { bool b; uint64_t u; int64_t i; double d; } v;
    void *bytes; size_t len;      // string (NUL-terminated) / data
    struct entry *entries;        // dictionary
    xpc_object_t *items; size_t count; // array
};

static xpc_object_t obj_new(xpc_type_t t) {
    xpc_object_t o = calloc(1, sizeof(*o));
    if (!o) abort();
    o->type = t; o->refs = 1;
    return o;
}
xpc_type_t xpc_get_type(xpc_object_t o) { return o ? o->type : NULL; }
xpc_object_t xpc_retain(xpc_object_t o) { if (o) o->refs++; return o; }
void xpc_release(xpc_object_t o) {
    if (!o || --o->refs > 0) return;
    for (struct entry *e = o->entries, *n; e; e = n) { n = e->next; free(e->key); xpc_release(e->value); free(e); }
    for (size_t i = 0; i < o->count; i++) xpc_release(o->items[i]);
    free(o->items); free(o->bytes); free(o);
}
xpc_object_t xpc_bool_create(bool v) { xpc_object_t o = obj_new(XPC_TYPE_BOOL); o->v.b = v; return o; }
xpc_object_t xpc_uint64_create(uint64_t v) { xpc_object_t o = obj_new(XPC_TYPE_UINT64); o->v.u = v; return o; }
xpc_object_t xpc_int64_create(int64_t v) { xpc_object_t o = obj_new(XPC_TYPE_INT64); o->v.i = v; return o; }
xpc_object_t xpc_double_create(double v) { xpc_object_t o = obj_new(XPC_TYPE_DOUBLE); o->v.d = v; return o; }
xpc_object_t xpc_string_create(const char *s) {
    xpc_object_t o = obj_new(XPC_TYPE_STRING); o->len = strlen(s);
    o->bytes = malloc(o->len + 1); if (!o->bytes) abort(); memcpy(o->bytes, s, o->len + 1); return o;
}
xpc_object_t xpc_data_create(const void *bytes, size_t len) {
    xpc_object_t o = obj_new(XPC_TYPE_DATA); o->len = len;
    o->bytes = malloc(len ? len : 1); if (!o->bytes) abort(); if (len) memcpy(o->bytes, bytes, len); return o;
}
xpc_object_t xpc_dictionary_create(const char *const *keys, const xpc_object_t *values, size_t count) {
    xpc_object_t d = obj_new(XPC_TYPE_DICTIONARY);
    for (size_t i = 0; i < count; i++) xpc_dictionary_set_value(d, keys[i], values[i]);
    return d;
}
xpc_object_t xpc_array_create(const xpc_object_t *objects, size_t count) {
    xpc_object_t a = obj_new(XPC_TYPE_ARRAY);
    if (count) { a->items = calloc(count, sizeof(xpc_object_t)); if (!a->items) abort(); }
    for (size_t i = 0; i < count; i++) a->items[i] = xpc_retain(objects[i]);
    a->count = count;
    return a;
}
bool xpc_bool_get_value(xpc_object_t o) { return o && o->type == XPC_TYPE_BOOL ? o->v.b : false; }
uint64_t xpc_uint64_get_value(xpc_object_t o) { return o && o->type == XPC_TYPE_UINT64 ? o->v.u : 0; }
int64_t xpc_int64_get_value(xpc_object_t o) { return o && o->type == XPC_TYPE_INT64 ? o->v.i : 0; }
double xpc_double_get_value(xpc_object_t o) { return o && o->type == XPC_TYPE_DOUBLE ? o->v.d : 0; }
const char *xpc_string_get_string_ptr(xpc_object_t o) { return o && o->type == XPC_TYPE_STRING ? o->bytes : NULL; }

xpc_object_t xpc_dictionary_get_value(xpc_object_t d, const char *key) {
    if (!d || d->type != XPC_TYPE_DICTIONARY || !key) return NULL;
    for (struct entry *e = d->entries; e; e = e->next) if (!strcmp(e->key, key)) return e->value;
    return NULL;
}
void xpc_dictionary_set_value(xpc_object_t d, const char *key, xpc_object_t v) {
    if (!d || d->type != XPC_TYPE_DICTIONARY || !key) return;
    for (struct entry **pe = &d->entries; *pe; pe = &(*pe)->next) {
        if (!strcmp((*pe)->key, key)) {
            struct entry *e = *pe;
            if (v) { xpc_retain(v); xpc_release(e->value); e->value = v; }
            else { *pe = e->next; free(e->key); xpc_release(e->value); free(e); }
            return;
        }
    }
    if (!v) return;
    struct entry *e = calloc(1, sizeof(*e)); if (!e) abort();
    e->key = strdup(key); if (!e->key) abort();
    e->value = xpc_retain(v); e->next = d->entries; d->entries = e;
}
size_t xpc_dictionary_get_count(xpc_object_t d) {
    size_t n = 0; if (d && d->type == XPC_TYPE_DICTIONARY) for (struct entry *e = d->entries; e; e = e->next) n++; return n;
}
bool xpc_dictionary_get_bool(xpc_object_t d, const char *k) { return xpc_bool_get_value(xpc_dictionary_get_value(d, k)); }
uint64_t xpc_dictionary_get_uint64(xpc_object_t d, const char *k) { return xpc_uint64_get_value(xpc_dictionary_get_value(d, k)); }
int64_t xpc_dictionary_get_int64(xpc_object_t d, const char *k) { return xpc_int64_get_value(xpc_dictionary_get_value(d, k)); }
double xpc_dictionary_get_double(xpc_object_t d, const char *k) { return xpc_double_get_value(xpc_dictionary_get_value(d, k)); }
const char *xpc_dictionary_get_string(xpc_object_t d, const char *k) { return xpc_string_get_string_ptr(xpc_dictionary_get_value(d, k)); }
const void *xpc_dictionary_get_data(xpc_object_t d, const char *k, size_t *len) {
    xpc_object_t o = xpc_dictionary_get_value(d, k);
    if (!o || o->type != XPC_TYPE_DATA) { if (len) *len = 0; return NULL; }
    if (len) *len = o->len;
    return o->bytes;
}
xpc_object_t xpc_dictionary_get_array(xpc_object_t d, const char *k) {
    xpc_object_t o = xpc_dictionary_get_value(d, k); return o && o->type == XPC_TYPE_ARRAY ? o : NULL;
}
xpc_object_t xpc_dictionary_get_dictionary(xpc_object_t d, const char *k) {
    xpc_object_t o = xpc_dictionary_get_value(d, k); return o && o->type == XPC_TYPE_DICTIONARY ? o : NULL;
}
// File descriptors and Mach ports cannot travel in a fuzz input: report "absent", as libxpc
// does for a missing key.
int xpc_dictionary_dup_fd(xpc_object_t d, const char *k) { (void)d; (void)k; return -1; }
mach_port_t xpc_dictionary_extract_mach_recv(xpc_object_t d, const char *k) { (void)d; (void)k; return 0; }
mach_port_t xpc_dictionary_copy_mach_send(xpc_object_t d, const char *k) { (void)d; (void)k; return 0; }
void xpc_dictionary_set_mach_recv(xpc_object_t d, const char *k, mach_port_t p) { xpc_dictionary_set_uint64(d, k, p); }
void xpc_dictionary_set_mach_send(xpc_object_t d, const char *k, mach_port_t p) { xpc_dictionary_set_uint64(d, k, p); }
void xpc_dictionary_set_fd(xpc_object_t d, const char *k, int fd) { xpc_dictionary_set_int64(d, k, fd); }
#define SETTER(name, type, ctor) \
    void xpc_dictionary_set_##name(xpc_object_t d, const char *k, type v) { \
        xpc_object_t o = ctor(v); xpc_dictionary_set_value(d, k, o); xpc_release(o); }
SETTER(bool, bool, xpc_bool_create)
SETTER(uint64, uint64_t, xpc_uint64_create)
SETTER(int64, int64_t, xpc_int64_create)
SETTER(string, const char *, xpc_string_create)
void xpc_dictionary_set_data(xpc_object_t d, const char *k, const void *b, size_t n) {
    xpc_object_t o = xpc_data_create(b, n); xpc_dictionary_set_value(d, k, o); xpc_release(o);
}
xpc_object_t xpc_dictionary_create_reply(xpc_object_t original) {
    if (!original || original->type != XPC_TYPE_DICTIONARY) return NULL;
    return obj_new(XPC_TYPE_DICTIONARY);
}
void xpc_dictionary_get_audit_token(xpc_object_t d, audit_token_t *token) { (void)d; memset(token, 0, sizeof(*token)); }

// The last reply jbserver sent (xpc_pipe_routine_reply), for callers that want to inspect it.
xpc_object_t mayhem_last_reply;
int xpc_pipe_routine_reply(xpc_object_t reply) {
    if (mayhem_last_reply) xpc_release(mayhem_last_reply);
    mayhem_last_reply = xpc_retain(reply);
    return 0;
}
xpc_object_t xpc_dictionary_create_empty(void) { return obj_new(XPC_TYPE_DICTIONARY); }
