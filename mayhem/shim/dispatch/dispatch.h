#ifndef MAYHEM_SHIM_DISPATCH_H
#define MAYHEM_SHIM_DISPATCH_H
typedef long dispatch_once_t;
static inline void dispatch_once(dispatch_once_t *p, void (^b)(void)) { if (!*p) { *p = 1; b(); } }
#endif
