#ifndef ATTO_GENERATION_INTERNAL_H
#define ATTO_GENERATION_INTERNAL_H
#include "atto_generation.h"

/* Internal two-phase disposal; begin/end share registry serialization.
 * Exactly one end follows a successful begin, after normal callback return.
 * No caller may read job.resource after successful disposal. */
typedef struct {
    void *resource;
    atto_gen_dispose_fn dispose;
} atto_disposal;
atto_gen_status atto_gen_collect_begin(atto_generation_registry *r, uint64_t id,
                                       atto_disposal *job);
atto_gen_status atto_gen_collect_end(atto_generation_registry *r, uint64_t id,
                                     const atto_disposal *job, int result);
#endif
