#ifndef ATTO_ROUTING_H
#define ATTO_ROUTING_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define ATTO_HOTLOAD_BPS_TOTAL UINT32_C(10000)
/* Canonical splitmix64(key XOR salt), reduced to basis points. This is
 * deterministic cohort selection, not a cryptographic hash or authorization. */
uint32_t atto_hotload_bucket_v1(uint64_t salt, uint64_t key);
#ifdef __cplusplus
}
#endif
#endif
