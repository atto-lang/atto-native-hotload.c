#include "atto_image.h"
#include <stddef.h>

_Static_assert(sizeof(atto_image_descriptor_v1) == 56, "v1 descriptor size");
_Static_assert(offsetof(atto_image_descriptor_v1, supervisor_protocol_id) == 48,
               "v1 descriptor final field offset");
_Static_assert(sizeof(atto_image_export_v1) == 64, "v1 exported descriptor size");
_Static_assert(offsetof(atto_image_export_v1, slot_capacity) == 56, "v1 slot capacity offset");

atto_image_status atto_image_validate_v1(const atto_image_descriptor_v1 *d)
{
    if (!d || d->magic != ATTO_IMAGE_MAGIC_V1 || d->abi_version != ATTO_IMAGE_ABI_V1 ||
        d->field_count < 1 || d->field_count > 4096 ||
        (d->flags & ~ATTO_IMAGE_TASK_PROFILE_V1) || !d->supervisor_protocol_id)
        return ATTO_IMAGE_INVALID;
    return ATTO_IMAGE_OK;
}

atto_image_status atto_image_compatible_v1(const atto_image_descriptor_v1 *stable,
                                           const atto_image_descriptor_v1 *candidate)
{
    if (atto_image_validate_v1(stable) != ATTO_IMAGE_OK ||
        atto_image_validate_v1(candidate) != ATTO_IMAGE_OK)
        return ATTO_IMAGE_INVALID;
    if (stable->flags || candidate->flags ||
        stable->field_count != candidate->field_count ||
        stable->state_schema_id != candidate->state_schema_id ||
        stable->protocol_id != candidate->protocol_id ||
        stable->supervisor_protocol_id != candidate->supervisor_protocol_id)
        return ATTO_IMAGE_INCOMPATIBLE;
    return ATTO_IMAGE_OK;
}
