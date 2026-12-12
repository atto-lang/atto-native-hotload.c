#ifndef ATTO_GENERATION_H
#define ATTO_GENERATION_H
#include <stdint.h>
#include "atto_image.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct atto_generation atto_generation;
typedef struct atto_generation_registry atto_generation_registry;
typedef enum {
    ATTO_GEN_OK = 0, ATTO_GEN_INVALID, ATTO_GEN_STALE,
    ATTO_GEN_BUSY, ATTO_GEN_LIMIT, ATTO_GEN_DISPOSE_FAILED
} atto_gen_status;
typedef struct {
    const atto_generation_registry *owner;
    uint64_t ticket;
} atto_gen_lease;

/* Registry transitions are internally serialized; destruction requires exclusive
 * lifetime ownership. Lease users must coordinate use/release. No fairness or
 * hard-real-time bound. Trusted host resources; authentication is external.
 * Checked registries require matching synchronous image descriptors. */
atto_generation_registry *atto_gen_create(void);
atto_gen_status atto_gen_destroy(atto_generation_registry *r);
atto_gen_status atto_gen_stage(atto_generation_registry *r, uint64_t *id);
/* On successful stage_owned, ownership of a unique non-null resource transfers
 * to the registry; on failure it remains with the caller. The disposer runs
 * only after retirement and zero pins, outside the registry gate.
 * A nonzero result must leave ownership intact
 * for a later safe retry. Never retry an ambiguous OS close: its adapter must
 * retain a quarantined resource and report failure. No raw executable pointer
 * may escape the lifetime of its lease. */
typedef int (*atto_gen_dispose_fn)(void *resource);
atto_gen_status atto_gen_stage_owned(atto_generation_registry *r, void *resource,
                                     atto_gen_dispose_fn dispose, uint64_t *id);
atto_gen_status atto_gen_owned_resource(atto_generation_registry *r,
                                        atto_gen_lease lease, void **out);
/* Checked registry copies its immutable baseline; raw stage paths are denied. */
atto_generation_registry *atto_gen_create_checked_v1(const atto_image_descriptor_v1 *baseline);
atto_gen_status atto_gen_stage_checked_image_v1(atto_generation_registry *r, void *image,
    const atto_image_descriptor_v1 *descriptor, uint64_t *id);
atto_gen_status atto_gen_stage_checked_owned_v1(atto_generation_registry *r, void *image,
    atto_gen_dispose_fn dispose, const atto_image_descriptor_v1 *descriptor, uint64_t *id);
/* Transfer-mode images must be collected with collect_image; managed images
 * must use collect. Mixing the two modes is rejected without losing ownership. */
atto_gen_status atto_gen_stage_image(atto_generation_registry *r, void *image, uint64_t *id);
atto_gen_status atto_gen_image_for_lease(atto_generation_registry *r, atto_gen_lease lease, void **out);
atto_gen_status atto_gen_collect_image(atto_generation_registry *r, uint64_t id, void **out);
/* Named admission is restricted to READY/ACTIVE; retain continues existing work. */
atto_gen_status atto_gen_pin(atto_generation_registry *r, uint64_t id, atto_gen_lease *lease);
atto_gen_status atto_gen_pin_for_schema(atto_generation_registry *r, uint64_t id,
    uint64_t schema, atto_gen_lease *lease);
atto_gen_status atto_gen_publish(atto_generation_registry *r, uint64_t id,
                                 uint64_t expected_epoch);
atto_gen_status atto_gen_clear(atto_generation_registry *r, uint64_t expected_epoch);
atto_gen_status atto_gen_current(const atto_generation_registry *r,
                                 uint64_t *id, uint64_t *epoch);
atto_gen_status atto_gen_acquire(atto_generation_registry *r,
                                 atto_gen_lease *lease, uint64_t *id);
/* Derive an independent lease from a live lease, even after publication has
 * moved on or retirement has begun. This is continuation of existing work,
 * not authorization to admit a new turn. On failure outputs are unchanged.
 * Output storage must not replace a still-owned lease. Registry lifetime
 * rules above apply. */
atto_gen_status atto_gen_retain(atto_generation_registry *r, atto_gen_lease parent,
                                 atto_gen_lease *lease, uint64_t *id);
atto_gen_status atto_gen_release(atto_generation_registry *r, atto_gen_lease lease);
atto_gen_status atto_gen_retire(atto_generation_registry *r, uint64_t id);
atto_gen_status atto_gen_collect(atto_generation_registry *r, uint64_t id);
#ifdef __cplusplus
}
#endif
#endif
