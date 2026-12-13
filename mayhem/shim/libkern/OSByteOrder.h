#ifndef MAYHEM_SHIM_OSBYTEORDER_H
#define MAYHEM_SHIM_OSBYTEORDER_H
#include <endian.h>
#include <stdint.h>
#define OSSwapInt16(x) __builtin_bswap16((uint16_t)(x))
#define OSSwapInt32(x) __builtin_bswap32((uint32_t)(x))
#define OSSwapInt64(x) __builtin_bswap64((uint64_t)(x))
#define OSSwapBigToHostInt16(x) be16toh(x)
#define OSSwapBigToHostInt32(x) be32toh(x)
#define OSSwapBigToHostInt64(x) be64toh(x)
#define OSSwapHostToBigInt16(x) htobe16(x)
#define OSSwapHostToBigInt32(x) htobe32(x)
#define OSSwapHostToBigInt64(x) htobe64(x)
#define OSSwapLittleToHostInt16(x) le16toh(x)
#define OSSwapLittleToHostInt32(x) le32toh(x)
#define OSSwapLittleToHostInt64(x) le64toh(x)
#define OSSwapHostToLittleInt16(x) htole16(x)
#define OSSwapHostToLittleInt32(x) htole32(x)
#define OSSwapHostToLittleInt64(x) htole64(x)
#endif
