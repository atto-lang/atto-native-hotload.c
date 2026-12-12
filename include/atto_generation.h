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

/* Experimental bounded ledger. All calls on one registry MUST be externally
 * serialized, including acquisition and publication. Handles expire at registry
 * destruction; callers must not reuse them after that point. No executable
 * image ownership, authentication or state compatibility is implied. */
atto_generation_registry *atto_gen_create(void);
atto_gen_status atto_gen_destroy(atto_generation_registry *r);
atto_gen_status atto_gen_stage(atto_generation_registry *r, uint64_t *id);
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
 * Output storage must not replace a still-owned lease. External serialization
 * and registry lifetime rules above apply. */
atto_gen_status atto_gen_retain(atto_generation_registry *r, atto_gen_lease parent,
                                 atto_gen_lease *lease, uint64_t *id);
atto_gen_status atto_gen_release(atto_generation_registry *r, atto_gen_lease lease);
atto_gen_status atto_gen_retire(atto_generation_registry *r, uint64_t id);
atto_gen_status atto_gen_collect(atto_generation_registry *r, uint64_t id);
#ifdef __cplusplus
}
#endif
#endif
