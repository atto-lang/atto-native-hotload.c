#ifndef ATTO_ACTOR_IMAGE_ABI_V1_H
#define ATTO_ACTOR_IMAGE_ABI_V1_H
#include "atto_image.h"

/* Compatibility spelling for the one canonical native descriptor policy. */
#define ATTO_IMAGE_VERSION_V1 ATTO_IMAGE_ABI_V1
typedef atto_image_descriptor_v1 atto_actor_image_abi_v1;
typedef atto_image_status atto_image_abi_status;
#define ATTO_IMAGE_ABI_OK ATTO_IMAGE_OK
#define ATTO_IMAGE_ABI_INVALID ATTO_IMAGE_INVALID
#define ATTO_IMAGE_ABI_INCOMPATIBLE ATTO_IMAGE_INCOMPATIBLE

static inline atto_image_abi_status atto_image_abi_check_v1(
    const atto_actor_image_abi_v1 *stable,
    const atto_actor_image_abi_v1 *candidate)
{
    return atto_image_compatible_v1(stable, candidate);
}
#endif
