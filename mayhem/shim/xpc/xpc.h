/* Minimal libxpc object model for the Linux harness build (Dopamine's jbserver dispatch).
 * Implemented in mayhem/harnesses/xpc_shim.c. Only what jbserver.c / jbsettings.c use. */
#ifndef MAYHEM_SHIM_XPC_H
#define MAYHEM_SHIM_XPC_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <mach/mach.h>

typedef struct mayhem_xpc_object *xpc_object_t;
typedef const struct mayhem_xpc_type *xpc_type_t;
struct mayhem_xpc_type { const char *name; };
extern const struct mayhem_xpc_type _xpc_type_dictionary, _xpc_type_bool, _xpc_type_uint64,
    _xpc_type_int64, _xpc_type_string, _xpc_type_data, _xpc_type_double, _xpc_type_array;
#define XPC_TYPE_DICTIONARY (&_xpc_type_dictionary)
#define XPC_TYPE_BOOL (&_xpc_type_bool)
#define XPC_TYPE_UINT64 (&_xpc_type_uint64)
#define XPC_TYPE_INT64 (&_xpc_type_int64)
#define XPC_TYPE_STRING (&_xpc_type_string)
#define XPC_TYPE_DATA (&_xpc_type_data)
#define XPC_TYPE_DOUBLE (&_xpc_type_double)
#define XPC_TYPE_ARRAY (&_xpc_type_array)

xpc_type_t xpc_get_type(xpc_object_t o);
xpc_object_t xpc_retain(xpc_object_t o);
void xpc_release(xpc_object_t o);

xpc_object_t xpc_dictionary_create(const char *const *keys, const xpc_object_t *values, size_t count);
xpc_object_t xpc_array_create(const xpc_object_t *objects, size_t count);
xpc_object_t xpc_bool_create(bool v);
xpc_object_t xpc_uint64_create(uint64_t v);
xpc_object_t xpc_int64_create(int64_t v);
xpc_object_t xpc_double_create(double v);
xpc_object_t xpc_string_create(const char *s);
xpc_object_t xpc_data_create(const void *bytes, size_t len);
bool xpc_bool_get_value(xpc_object_t o);
uint64_t xpc_uint64_get_value(xpc_object_t o);
int64_t xpc_int64_get_value(xpc_object_t o);
double xpc_double_get_value(xpc_object_t o);
const char *xpc_string_get_string_ptr(xpc_object_t o);

xpc_object_t xpc_dictionary_get_value(xpc_object_t d, const char *key);
void xpc_dictionary_set_value(xpc_object_t d, const char *key, xpc_object_t v);
bool xpc_dictionary_get_bool(xpc_object_t d, const char *key);
uint64_t xpc_dictionary_get_uint64(xpc_object_t d, const char *key);
int64_t xpc_dictionary_get_int64(xpc_object_t d, const char *key);
double xpc_dictionary_get_double(xpc_object_t d, const char *key);
const char *xpc_dictionary_get_string(xpc_object_t d, const char *key);
const void *xpc_dictionary_get_data(xpc_object_t d, const char *key, size_t *len);
xpc_object_t xpc_dictionary_get_array(xpc_object_t d, const char *key);
xpc_object_t xpc_dictionary_get_dictionary(xpc_object_t d, const char *key);
int xpc_dictionary_dup_fd(xpc_object_t d, const char *key);
void xpc_dictionary_set_bool(xpc_object_t d, const char *key, bool v);
void xpc_dictionary_set_uint64(xpc_object_t d, const char *key, uint64_t v);
void xpc_dictionary_set_int64(xpc_object_t d, const char *key, int64_t v);
void xpc_dictionary_set_string(xpc_object_t d, const char *key, const char *v);
void xpc_dictionary_set_data(xpc_object_t d, const char *key, const void *bytes, size_t len);
void xpc_dictionary_set_fd(xpc_object_t d, const char *key, int fd);
xpc_object_t xpc_dictionary_create_reply(xpc_object_t original);
xpc_object_t xpc_dictionary_create_empty(void);
size_t xpc_dictionary_get_count(xpc_object_t d);
#endif
