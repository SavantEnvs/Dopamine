/* Private libxpc / Mach bits jbserver.h uses (see xpc/xpc.h). */
#ifndef MAYHEM_SHIM_XPC_PRIVATE_H
#define MAYHEM_SHIM_XPC_PRIVATE_H
#include <xpc/xpc.h>
#include <limits.h>
typedef struct { unsigned int val[8]; } audit_token_t;
void xpc_dictionary_get_audit_token(xpc_object_t d, audit_token_t *token);
mach_port_t xpc_dictionary_extract_mach_recv(xpc_object_t d, const char *key);
mach_port_t xpc_dictionary_copy_mach_send(xpc_object_t d, const char *key);
void xpc_dictionary_set_mach_recv(xpc_object_t d, const char *key, mach_port_t p);
void xpc_dictionary_set_mach_send(xpc_object_t d, const char *key, mach_port_t p);
int xpc_pipe_routine_reply(xpc_object_t reply);
#endif
