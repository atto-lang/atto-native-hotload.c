#ifndef ATTO_GENERATION_H
#define ATTO_GENERATION_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct atto_generation atto_generation;
typedef struct atto_generation_registry atto_generation_registry;
typedef enum {
    ATTO_GEN_OK = 0, ATTO_GEN_INVALID, ATTO_GEN_STALE,
    ATTO_GEN_BUSY, ATTO_GEN_LIMIT
} atto_gen_status;
typedef struct {
    const atto_generation_registry *owner;
    uint64_t ticket;
} atto_gen_lease;

/* Experimental bounded ledger. Registry operations are internally serialized.
 * Destroy requires exclusive lifetime ownership: no concurrent or future calls.
 * Lease use/release must be coordinated by its owner; handles expire on destruction.
 * No fairness, bounded wait or hard-real-time guarantee. Image handles are
 * trusted host resources; authentication and compatibility remain external. */
atto_generation_registry *atto_gen_create(void);
atto_gen_status atto_gen_destroy(atto_generation_registry *r);
atto_gen_status atto_gen_stage(atto_generation_registry *r, uint64_t *id);
/* Transfer one unique, non-null host image handle on successful staging.
 * The caller must not close it or register it in another registry. */
atto_gen_status atto_gen_stage_image(atto_generation_registry *r, void *image, uint64_t *id);
/* Borrow the handle only for the lifetime of this live lease. */
atto_gen_status atto_gen_image_for_lease(atto_generation_registry *r, atto_gen_lease lease, void **image);
/* Transfer the retired, unpinned image back to the caller for disposal.
 * Failure leaves the output unchanged. Never invoke loader callbacks here. */
atto_gen_status atto_gen_collect_image(atto_generation_registry *r, uint64_t id, void **image);
atto_gen_status atto_gen_publish(atto_generation_registry *r, uint64_t id,
                                 uint64_t expected_epoch);
atto_gen_status atto_gen_clear(atto_generation_registry *r, uint64_t expected_epoch);
atto_gen_status atto_gen_current(const atto_generation_registry *r,
                                 uint64_t *id, uint64_t *epoch);
atto_gen_status atto_gen_acquire(atto_generation_registry *r,
                                 atto_gen_lease *lease, uint64_t *id);
/* Admit a pin on a named READY or ACTIVE generation, including a staged
 * migration candidate. No new pins after retirement. Existing pins survive. */
atto_gen_status atto_gen_pin(atto_generation_registry *r, uint64_t id,
                             atto_gen_lease *lease);
atto_gen_status atto_gen_release(atto_generation_registry *r, atto_gen_lease lease);
atto_gen_status atto_gen_retire(atto_generation_registry *r, uint64_t id);
atto_gen_status atto_gen_collect(atto_generation_registry *r, uint64_t id);
#ifdef __cplusplus
}
#endif
#endif
