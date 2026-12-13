#ifndef MAYHEM_SHIM_MACH_H
#define MAYHEM_SHIM_MACH_H
#include <stdint.h>
#include <mach/machine.h>
#include <mach/vm_prot.h>
typedef int kern_return_t;
typedef unsigned int mach_port_t;
typedef mach_port_t task_port_t;
typedef mach_port_t task_t;
typedef uint64_t vm_address_t;
typedef uint64_t vm_size_t;
#define KERN_SUCCESS 0
typedef unsigned int mach_msg_bits_t;
typedef unsigned int mach_msg_size_t;
typedef int mach_msg_id_t;
typedef unsigned int mach_port_name_t;
typedef struct {
    mach_msg_bits_t msgh_bits;
    mach_msg_size_t msgh_size;
    mach_port_t msgh_remote_port;
    mach_port_t msgh_local_port;
    mach_port_name_t msgh_voucher_port;
    mach_msg_id_t msgh_id;
} mach_msg_header_t;
typedef struct { mach_msg_size_t msgh_descriptor_count; } mach_msg_body_t;
#endif
