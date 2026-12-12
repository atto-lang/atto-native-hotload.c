#include "atto_generation_internal.h"
#include <stdlib.h>

enum { GEN_CAP = 8, LEASE_CAP = 32 };
enum { FREE = 0, READY, ACTIVE, RETIRING, DISPOSING };
typedef struct { uint64_t id; unsigned state, pins; void *resource; uintptr_t resource_key; atto_gen_dispose_fn dispose; } gen_slot;
typedef struct { uint64_t ticket; unsigned index; } lease_slot;
struct atto_generation_registry {
    uint64_t last_id, last_ticket, epoch, active;
    gen_slot gens[GEN_CAP];
    lease_slot leases[LEASE_CAP];
};

static gen_slot *find(atto_generation_registry *r, uint64_t id)
{
    if (!r || !id) return NULL;
    for (unsigned i = 0; i < GEN_CAP; ++i)
        if (r->gens[i].id == id) return &r->gens[i];
    return NULL;
}

atto_generation_registry *atto_gen_create(void)
{
    return calloc(1, sizeof(atto_generation_registry));
}

atto_gen_status atto_gen_destroy(atto_generation_registry *r)
{
    if (!r) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < GEN_CAP; ++i)
        if (r->gens[i].state != FREE) return ATTO_GEN_BUSY;
    free(r);
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_stage(atto_generation_registry *r, uint64_t *id)
{
    if (!r || !id) return ATTO_GEN_INVALID;
    if (r->last_id == UINT64_MAX) return ATTO_GEN_LIMIT;
    for (unsigned i = 0; i < GEN_CAP; ++i) {
        if (r->gens[i].state == FREE) {
            r->gens[i] = (gen_slot){.id=++r->last_id, .state=READY};
            *id = r->last_id;
            return ATTO_GEN_OK;
        }
    }
    return ATTO_GEN_LIMIT;
}

atto_gen_status atto_gen_stage_owned(atto_generation_registry *r, void *resource,
                                     atto_gen_dispose_fn dispose, uint64_t *id)
{
    if (!r || !resource || !dispose || !id) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < GEN_CAP; ++i)
        if (r->gens[i].state != FREE && r->gens[i].resource_key == (uintptr_t)resource) return ATTO_GEN_INVALID;
    atto_gen_status s = atto_gen_stage(r, id);
    if (s != ATTO_GEN_OK) return s;
    gen_slot *g = find(r, *id);
    g->resource = resource;
    g->resource_key = (uintptr_t)resource;
    g->dispose = dispose;
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_owned_resource(atto_generation_registry *r,
                                        atto_gen_lease lease, void **out)
{
    if (!r || !out || lease.owner != r || !lease.ticket) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < LEASE_CAP; ++i) {
        if (r->leases[i].ticket == lease.ticket) {
            gen_slot *g = &r->gens[r->leases[i].index];
            if (!g->resource) return ATTO_GEN_INVALID;
            *out = g->resource;
            return ATTO_GEN_OK;
        }
    }
    return ATTO_GEN_STALE;
}

atto_gen_status atto_gen_publish(atto_generation_registry *r, uint64_t id,
                                 uint64_t expected_epoch)
{
    if (!r) return ATTO_GEN_INVALID;
    if (expected_epoch != r->epoch) return ATTO_GEN_STALE;
    gen_slot *next = find(r, id);
    if (!next || next->state != READY) return ATTO_GEN_INVALID;
    if (r->epoch == UINT64_MAX) return ATTO_GEN_LIMIT;
    gen_slot *old = find(r, r->active);
    if (old) old->state = READY;
    next->state = ACTIVE;
    r->active = id;
    ++r->epoch;
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_clear(atto_generation_registry *r, uint64_t expected_epoch)
{
    if (!r) return ATTO_GEN_INVALID;
    if (expected_epoch != r->epoch) return ATTO_GEN_STALE;
    gen_slot *old = find(r, r->active);
    if (!old) return ATTO_GEN_INVALID;
    if (r->epoch == UINT64_MAX) return ATTO_GEN_LIMIT;
    old->state = READY;
    r->active = 0;
    ++r->epoch;
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_current(const atto_generation_registry *r,
                                 uint64_t *id, uint64_t *epoch)
{
    if (!r || !id || !epoch || id == epoch) return ATTO_GEN_INVALID;
    *id = r->active;
    *epoch = r->epoch;
    return ATTO_GEN_OK;
}

static atto_gen_status pin(atto_generation_registry *r, gen_slot *g,
                            atto_gen_lease *lease, uint64_t *id)
{
    if (r->last_ticket == UINT64_MAX) return ATTO_GEN_LIMIT;
    for (unsigned i = 0; i < LEASE_CAP; ++i) {
        if (!r->leases[i].ticket) {
            r->leases[i] = (lease_slot){++r->last_ticket, (unsigned)(g - r->gens)};
            ++g->pins;
            *lease = (atto_gen_lease){r, r->last_ticket};
            *id = g->id;
            return ATTO_GEN_OK;
        }
    }
    return ATTO_GEN_LIMIT;
}

atto_gen_status atto_gen_acquire(atto_generation_registry *r,
                                 atto_gen_lease *lease, uint64_t *id)
{
    if (!r || !lease || !id) return ATTO_GEN_INVALID;
    gen_slot *g = find(r, r->active);
    if (!g || g->state != ACTIVE) return ATTO_GEN_INVALID;
    return pin(r, g, lease, id);
}

atto_gen_status atto_gen_retain(atto_generation_registry *r, atto_gen_lease parent,
                                 atto_gen_lease *lease, uint64_t *id)
{
    if (!r || parent.owner != r || !parent.ticket || !lease || !id)
        return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < LEASE_CAP; ++i) {
        if (r->leases[i].ticket == parent.ticket)
            return pin(r, &r->gens[r->leases[i].index], lease, id);
    }
    return ATTO_GEN_STALE;
}

atto_gen_status atto_gen_release(atto_generation_registry *r, atto_gen_lease lease)
{
    if (!r || lease.owner != r || !lease.ticket) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < LEASE_CAP; ++i) {
        if (r->leases[i].ticket == lease.ticket) {
            --r->gens[r->leases[i].index].pins;
            r->leases[i] = (lease_slot){0, 0};
            return ATTO_GEN_OK;
        }
    }
    return ATTO_GEN_STALE;
}

atto_gen_status atto_gen_retire(atto_generation_registry *r, uint64_t id)
{
    gen_slot *g = find(r, id);
    if (!g) return ATTO_GEN_INVALID;
    if (g->state == ACTIVE) return ATTO_GEN_BUSY;
    if (g->state != READY) return ATTO_GEN_INVALID;
    g->state = RETIRING;
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_collect_begin(atto_generation_registry *r, uint64_t id,
                                       atto_disposal *job)
{
    gen_slot *g = find(r, id);
    if (!g || !job) return ATTO_GEN_INVALID;
    if (g->state == DISPOSING) return ATTO_GEN_BUSY;
    if (g->state != RETIRING) return ATTO_GEN_INVALID;
    if (g->pins) return ATTO_GEN_BUSY;
    *job = (atto_disposal){g->resource, g->dispose};
    /* Reserve the slot and integer identity until the callback returns.
     * The pointer itself may become invalid during successful disposal. */
    g->resource = NULL;
    g->state = DISPOSING;
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_collect_end(atto_generation_registry *r, uint64_t id,
                                     const atto_disposal *job, int result)
{
    gen_slot *g = find(r, id);
    if (!g || g->state != DISPOSING || !job) abort();
    if (result != 0) {
        g->resource = job->resource;
        g->state = RETIRING;
        return ATTO_GEN_DISPOSE_FAILED;
    }
    *g = (gen_slot){0};
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_collect(atto_generation_registry *r, uint64_t id)
{
    atto_disposal job;
    atto_gen_status s = atto_gen_collect_begin(r, id, &job);
    if (s != ATTO_GEN_OK) return s;
    int result = job.dispose ? job.dispose(job.resource) : 0;
    return atto_gen_collect_end(r, id, &job, result);
}
