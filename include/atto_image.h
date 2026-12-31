#ifndef ATTO_IMAGE_H
#define ATTO_IMAGE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct atto_image atto_image;
#define ATTO_IMAGE_MAGIC_V1 UINT64_C(0x3154434F4F545441)
#define ATTO_IMAGE_ABI_V1 UINT64_C(1)
#define ATTO_IMAGE_TASK_PROFILE_V1 UINT64_C(1)
/* The first seven words of a compiled image's descriptor, shared by every v1
 * reader. Not the whole exported object: see atto_image_export_v1. Native endian;
 * not a serialized format. Caller verifies actor type, target, and authenticity. */
typedef struct {
    uint64_t magic, abi_version, field_count, state_schema_id;
    uint64_t protocol_id, flags, supervisor_protocol_id;
} atto_image_descriptor_v1;
/* What a compiler exports as atto_actor_<Type>_abi_v1, word for word LLVM's
 * AttoActorCodeAbiV1. LLVM's loader reads all eight words and version 1 does not
 * say how many there are, so never export a bare prefix under that symbol.
 * slot_capacity: heap slots, field_count..4096. The checks below read only the
 * prefix; a host that keeps the live heap must also compare slot_capacity. */
typedef struct {
    atto_image_descriptor_v1 prefix;
    uint64_t slot_capacity;
} atto_image_export_v1;
typedef enum {
    ATTO_IMAGE_OK = 0, ATTO_IMAGE_INVALID = 1, ATTO_IMAGE_INCOMPATIBLE = 2
} atto_image_status;
/* Only trusted, readable descriptor objects. This does not authenticate code. */
atto_image_status atto_image_validate_v1(const atto_image_descriptor_v1 *d);
/* Same-schema synchronous profile only, matching LLVM v1 policy. */
atto_image_status atto_image_compatible_v1(const atto_image_descriptor_v1 *stable,
                                           const atto_image_descriptor_v1 *candidate);
#ifdef __cplusplus
}
#endif
#endif
