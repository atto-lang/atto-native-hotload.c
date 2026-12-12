#ifndef ATTO_ACTOR_IMAGE_ABI_V1_H
#define ATTO_ACTOR_IMAGE_ABI_V1_H
#include <stdint.h>
#include <stddef.h>
#define ATTO_IMAGE_MAGIC_V1 UINT64_C(0x3154434F4F545441)
#define ATTO_IMAGE_VERSION_V1 UINT64_C(1)
typedef struct {
    uint64_t magic, abi_version, field_count, state_schema_id;
    uint64_t protocol_id, flags, supervisor_protocol_id;
} atto_actor_image_abi_v1;
typedef enum {
    ATTO_IMAGE_ABI_OK = 0, ATTO_IMAGE_ABI_INVALID, ATTO_IMAGE_ABI_INCOMPATIBLE
} atto_image_abi_status;
/* Descriptor compatibility only. Caller must authenticate immutable image
 * bytes before loading any native code. V1 supports synchronous code-only swaps. */
static inline atto_image_abi_status atto_image_abi_check_v1(
    const atto_actor_image_abi_v1 *stable,
    const atto_actor_image_abi_v1 *candidate) {
    if (!stable || !candidate ||
        stable->magic != ATTO_IMAGE_MAGIC_V1 ||
        candidate->magic != ATTO_IMAGE_MAGIC_V1 ||
        stable->abi_version != ATTO_IMAGE_VERSION_V1 ||
        candidate->abi_version != ATTO_IMAGE_VERSION_V1)
        return ATTO_IMAGE_ABI_INVALID;
    if (stable->flags || candidate->flags ||
        stable->field_count != candidate->field_count ||
        stable->state_schema_id != candidate->state_schema_id ||
        stable->protocol_id != candidate->protocol_id ||
        stable->supervisor_protocol_id != candidate->supervisor_protocol_id)
        return ATTO_IMAGE_ABI_INCOMPATIBLE;
    return ATTO_IMAGE_ABI_OK;
}
#endif
