#include "atto_image_admission.h"
#include <stdlib.h>
#include <string.h>
struct atto_admitted_bytes { size_t length; uint8_t bytes[]; };
atto_admit_status atto_image_admit(const uint8_t *bytes, size_t length,
    size_t limit, atto_image_verify_fn verify, void *ctx,
    atto_admitted_bytes **out) {
    if (!out) return ATTO_ADMIT_INVALID;
    *out = NULL;
    if (!bytes || !length || !verify) return ATTO_ADMIT_INVALID;
    if (length > limit || length > SIZE_MAX - sizeof(atto_admitted_bytes))
        return ATTO_ADMIT_LIMIT;
    atto_admitted_bytes *image = malloc(sizeof(*image) + length);
    if (!image) return ATTO_ADMIT_NOMEM;
    image->length = length;
    memcpy(image->bytes, bytes, length);
    if (verify(image->bytes, length, ctx) != 1) {
        free(image);
        return ATTO_ADMIT_DENIED;
    }
    *out = image;
    return ATTO_ADMIT_OK;
}
const uint8_t *atto_admitted_data(const atto_admitted_bytes *image) {
    return image ? image->bytes : NULL;
}
size_t atto_admitted_size(const atto_admitted_bytes *image) {
    return image ? image->length : 0;
}
void atto_admitted_free(atto_admitted_bytes *image) { free(image); }
