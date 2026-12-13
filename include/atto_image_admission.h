#ifndef ATTO_IMAGE_ADMISSION_H
#define ATTO_IMAGE_ADMISSION_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct atto_admitted_bytes atto_admitted_bytes;
typedef enum {
    ATTO_ADMIT_OK=0, ATTO_ADMIT_INVALID, ATTO_ADMIT_LIMIT,
    ATTO_ADMIT_DENIED, ATTO_ADMIT_NOMEM
} atto_admit_status;
/* Trusted verifier must authenticate the exact snapshot against an authorized
 * signed manifest, including target, length and digest. Return exactly 1
 * on success. The callback must not mutate or retain the snapshot.
 * Caller serializes access and keeps input readable during the copy.
 * The output slot must not own an existing snapshot; release it first.
 * This is byte admission, NOT an executable loader or a sandbox. */
typedef int (*atto_image_verify_fn)(const uint8_t *, size_t, void *);
atto_admit_status atto_image_admit(const uint8_t *bytes, size_t length,
    size_t limit, atto_image_verify_fn verify, void *ctx,
    atto_admitted_bytes **out);
const uint8_t *atto_admitted_data(const atto_admitted_bytes *image);
size_t atto_admitted_size(const atto_admitted_bytes *image);
void atto_admitted_free(atto_admitted_bytes *image);
#ifdef __cplusplus
}
#endif
#endif
