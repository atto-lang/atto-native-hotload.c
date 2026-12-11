#include "atto_frame.h"
#include <stdlib.h>

struct atto_frame {
    atto_generation_registry *registry;
    atto_gen_lease lease;
    uint64_t generation;
    atto_frame_phase phase;
};

atto_frame *atto_frame_create(atto_generation_registry *registry)
{
    if (!registry) return NULL;
    atto_frame *f = calloc(1, sizeof *f);
    if (f) f->registry = registry;
    return f;
}

atto_gen_status atto_frame_destroy(atto_frame *f)
{
    if (!f) return ATTO_GEN_INVALID;
    if (f->phase != ATTO_FRAME_IDLE) return ATTO_GEN_BUSY;
    free(f);
    return ATTO_GEN_OK;
}

atto_gen_status atto_frame_begin(atto_frame *f, uint64_t *generation)
{
    if (!f || !generation) return ATTO_GEN_INVALID;
    if (f->phase != ATTO_FRAME_IDLE) return ATTO_GEN_BUSY;
    atto_gen_status s = atto_gen_acquire(f->registry, &f->lease, &f->generation);
    if (s != ATTO_GEN_OK) return s;
    f->phase = ATTO_FRAME_RUNNING;
    *generation = f->generation;
    return ATTO_GEN_OK;
}

atto_gen_status atto_frame_suspend(atto_frame *f)
{
    if (!f || f->phase != ATTO_FRAME_RUNNING) return ATTO_GEN_INVALID;
    f->phase = ATTO_FRAME_SUSPENDED;
    return ATTO_GEN_OK;
}

atto_gen_status atto_frame_resume(atto_frame *f, uint64_t *generation)
{
    if (!f || !generation || f->phase != ATTO_FRAME_SUSPENDED) return ATTO_GEN_INVALID;
    f->phase = ATTO_FRAME_RUNNING;
    *generation = f->generation;
    return ATTO_GEN_OK;
}

static atto_gen_status release_frame(atto_frame *f)
{
    atto_gen_status s = atto_gen_release(f->registry, f->lease);
    if (s != ATTO_GEN_OK) return s;
    f->lease = (atto_gen_lease){0};
    f->generation = 0;
    f->phase = ATTO_FRAME_IDLE;
    return ATTO_GEN_OK;
}

atto_gen_status atto_frame_finish(atto_frame *f)
{
    if (!f || f->phase != ATTO_FRAME_RUNNING) return ATTO_GEN_INVALID;
    return release_frame(f);
}

atto_gen_status atto_frame_cancel_complete(atto_frame *f)
{
    if (!f || f->phase == ATTO_FRAME_IDLE) return ATTO_GEN_INVALID;
    return release_frame(f);
}

atto_gen_status atto_frame_snapshot(const atto_frame *f, atto_frame_phase *phase, uint64_t *generation)
{
    if (!f || !phase || !generation) return ATTO_GEN_INVALID;
    *phase = f->phase;
    *generation = f->generation;
    return ATTO_GEN_OK;
}
