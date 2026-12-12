#include "atto_frame.h"
#include <stdlib.h>

struct atto_frame {
    atto_generation_registry *registry;
    atto_gen_lease lease;
    uint64_t generation, transition;
    atto_frame_phase phase;
    int cancel_requested;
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

static atto_frame_state state(const atto_frame *f)
{
    return (atto_frame_state){{f->registry, f->lease.ticket, f->transition}, f->generation};
}

static atto_gen_status validate(const atto_frame *f, atto_frame_token token)
{
    if (!f || token.owner != f->registry || !token.incarnation || !token.transition)
        return ATTO_GEN_INVALID;
    if (f->phase == ATTO_FRAME_IDLE || token.incarnation != f->lease.ticket ||
        token.transition != f->transition) return ATTO_GEN_STALE;
    return ATTO_GEN_OK;
}

atto_gen_status atto_frame_begin(atto_frame *f, atto_frame_state *out)
{
    if (!f || !out) return ATTO_GEN_INVALID;
    if (f->phase != ATTO_FRAME_IDLE) return ATTO_GEN_BUSY;
    atto_gen_status s = atto_gen_acquire(f->registry, &f->lease, &f->generation);
    if (s != ATTO_GEN_OK) return s;
    f->transition = 1;
    f->phase = ATTO_FRAME_RUNNING;
    f->cancel_requested = 0;
    *out = state(f);
    return ATTO_GEN_OK;
}

static atto_gen_status advance(atto_frame *f, atto_frame_token token,
                               atto_frame_phase from, atto_frame_phase to,
                               atto_frame_state *out)
{
    if (!out) return ATTO_GEN_INVALID;
    atto_gen_status s = validate(f, token);
    if (s != ATTO_GEN_OK) return s;
    if (f->phase != from) return ATTO_GEN_INVALID;
    if (f->transition == UINT64_MAX) return ATTO_GEN_LIMIT;
    ++f->transition;
    f->phase = to;
    *out = state(f);
    return ATTO_GEN_OK;
}

atto_gen_status atto_frame_suspend(atto_frame *f, atto_frame_token token, atto_frame_state *out)
{
    return advance(f, token, ATTO_FRAME_RUNNING, ATTO_FRAME_SUSPENDED, out);
}

atto_gen_status atto_frame_resume(atto_frame *f, atto_frame_token token, atto_frame_state *out)
{
    return advance(f, token, ATTO_FRAME_SUSPENDED, ATTO_FRAME_RUNNING, out);
}

static atto_gen_status release_frame(atto_frame *f)
{
    atto_gen_status s = atto_gen_release(f->registry, f->lease);
    if (s != ATTO_GEN_OK) return s;
    f->lease = (atto_gen_lease){0};
    f->generation = 0;
    f->transition = 0;
    f->phase = ATTO_FRAME_IDLE;
    f->cancel_requested = 0;
    return ATTO_GEN_OK;
}

atto_gen_status atto_frame_finish(atto_frame *f, atto_frame_token token)
{
    atto_gen_status s = validate(f, token);
    if (s != ATTO_GEN_OK) return s;
    if (f->phase != ATTO_FRAME_RUNNING) return ATTO_GEN_INVALID;
    return release_frame(f);
}

atto_gen_status atto_frame_request_cancel(atto_frame *f, atto_frame_token token)
{
    atto_gen_status s = validate(f, token);
    if (s == ATTO_GEN_OK) f->cancel_requested = 1;
    return s;
}

atto_gen_status atto_frame_cancel_requested(const atto_frame *f, atto_frame_token token, int *out)
{
    if (!out) return ATTO_GEN_INVALID;
    atto_gen_status s = validate(f, token);
    if (s == ATTO_GEN_OK) *out = f->cancel_requested;
    return s;
}

atto_gen_status atto_frame_cancel_complete(atto_frame *f, atto_frame_token token)
{
    atto_gen_status s = validate(f, token);
    if (s != ATTO_GEN_OK) return s;
    return release_frame(f);
}

atto_gen_status atto_frame_visit_owned(atto_frame *f, atto_frame_token token,
                                      atto_frame_visit_fn visit, void *context)
{
    if (!visit) return ATTO_GEN_INVALID;
    atto_gen_status s = validate(f, token);
    if (s != ATTO_GEN_OK) return s;
    if (f->phase != ATTO_FRAME_RUNNING) return ATTO_GEN_INVALID;
    void *resource = NULL;
    s = atto_gen_owned_resource(f->registry, f->lease, &resource);
    if (s == ATTO_GEN_OK) visit(resource, context);
    return s;
}

atto_gen_status atto_frame_snapshot(const atto_frame *f, atto_frame_phase *phase, uint64_t *generation)
{
    if (!f || !phase || !generation) return ATTO_GEN_INVALID;
    *phase = f->phase;
    *generation = f->generation;
    return ATTO_GEN_OK;
}
