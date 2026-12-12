#include "atto_generation_internal.h"
#include <stdlib.h>
#include <stdatomic.h>
#include <stdbool.h>

enum { GEN_CAP = 8, LEASE_CAP = 32 };
enum { FREE = 0, READY, ACTIVE, RETIRING, DISPOSING };
typedef struct { uint64_t id; unsigned state, pins; void *resource; uintptr_t resource_key; atto_gen_dispose_fn dispose; } gen_slot;
typedef struct { uint64_t ticket; unsigned index; } lease_slot;
struct atto_generation_registry {
    atomic_bool locked;
    bool checked;
    atto_image_descriptor_v1 baseline;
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
    atto_generation_registry *r = calloc(1, sizeof(*r));
    if (r) atomic_init(&r->locked, false);
    return r;
}

atto_gen_status atto_gen_destroy(atto_generation_registry *r)
{
    if (!r) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < GEN_CAP; ++i)
        if (r->gens[i].state != FREE) return ATTO_GEN_BUSY;
    free(r);
    return ATTO_GEN_OK;
}

static atto_gen_status gen_stage_locked(atto_generation_registry *r, uint64_t *id)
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

static atto_gen_status gen_stage_owned_locked(atto_generation_registry *r, void *resource,
                                     atto_gen_dispose_fn dispose, uint64_t *id)
{
    if (!r || !resource || !id) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < GEN_CAP; ++i)
        if (r->gens[i].state != FREE && r->gens[i].resource_key == (uintptr_t)resource) return ATTO_GEN_INVALID;
    atto_gen_status s = gen_stage_locked(r, id);
    if (s != ATTO_GEN_OK) return s;
    gen_slot *g = find(r, *id);
    g->resource = resource;
    g->resource_key = (uintptr_t)resource;
    g->dispose = dispose;
    return ATTO_GEN_OK;
}

static atto_gen_status gen_owned_resource_locked(atto_generation_registry *r,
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

static atto_gen_status gen_publish_locked(atto_generation_registry *r, uint64_t id,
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

static atto_gen_status gen_clear_locked(atto_generation_registry *r, uint64_t expected_epoch)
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

static atto_gen_status gen_current_locked(const atto_generation_registry *r,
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

static atto_gen_status gen_acquire_locked(atto_generation_registry *r,
                                 atto_gen_lease *lease, uint64_t *id)
{
    if (!r || !lease || !id) return ATTO_GEN_INVALID;
    gen_slot *g = find(r, r->active);
    if (!g || g->state != ACTIVE) return ATTO_GEN_INVALID;
    return pin(r, g, lease, id);
}

static atto_gen_status gen_retain_locked(atto_generation_registry *r, atto_gen_lease parent,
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

static atto_gen_status gen_release_locked(atto_generation_registry *r, atto_gen_lease lease)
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

static atto_gen_status gen_retire_locked(atto_generation_registry *r, uint64_t id)
{
    gen_slot *g = find(r, id);
    if (!g) return ATTO_GEN_INVALID;
    if (g->state == ACTIVE) return ATTO_GEN_BUSY;
    if (g->state != READY) return ATTO_GEN_INVALID;
    g->state = RETIRING;
    return ATTO_GEN_OK;
}

static atto_gen_status gen_collect_begin_locked(atto_generation_registry *r, uint64_t id,
                                       atto_disposal *job)
{
    gen_slot *g = find(r, id);
    if (!g || !job) return ATTO_GEN_INVALID;
    if (g->state == DISPOSING) return ATTO_GEN_BUSY;
    if (g->state != RETIRING) return ATTO_GEN_INVALID;
    if (g->pins) return ATTO_GEN_BUSY;
    if (g->resource && !g->dispose) return ATTO_GEN_INVALID;
    *job = (atto_disposal){g->resource, g->dispose};
    /* Reserve the slot and integer identity until the callback returns.
     * The pointer itself may become invalid during successful disposal. */
    g->resource = NULL;
    g->state = DISPOSING;
    return ATTO_GEN_OK;
}

static atto_gen_status gen_collect_end_locked(atto_generation_registry *r, uint64_t id,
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

/* All registry state transitions share this gate. No user or loader callback
 * runs under it. Destruction still requires exclusive lifetime ownership. */
static void lock_registry(atto_generation_registry *r)
{
    while (atomic_exchange_explicit(&r->locked, true, memory_order_acquire)) { }
}
static void unlock_registry(atto_generation_registry *r)
{
    atomic_store_explicit(&r->locked, false, memory_order_release);
}

atto_generation_registry *atto_gen_create_checked_v1(const atto_image_descriptor_v1 *baseline)
{
    if (atto_image_compatible_v1(baseline, baseline) != ATTO_IMAGE_OK ||
        !baseline->state_schema_id) return NULL;
    atto_generation_registry *r = atto_gen_create();
    if (r) { r->checked = true; r->baseline = *baseline; }
    return r;
}

static atto_gen_status gen_pin_locked(atto_generation_registry *r, uint64_t id,
                                      atto_gen_lease *lease)
{
    if (!lease) return ATTO_GEN_INVALID;
    gen_slot *g = find(r, id);
    if (!g || (g->state != READY && g->state != ACTIVE)) return ATTO_GEN_INVALID;
    uint64_t actual;
    return pin(r, g, lease, &actual);
}

static atto_gen_status gen_collect_image_locked(atto_generation_registry *r, uint64_t id, void **out)
{
    gen_slot *g = find(r, id);
    if (!g || !out) return ATTO_GEN_INVALID;
    if (g->state == DISPOSING) return ATTO_GEN_BUSY;
    if (g->state != RETIRING || !g->resource || g->dispose) return ATTO_GEN_INVALID;
    if (g->pins) return ATTO_GEN_BUSY;
    *out = g->resource;
    *g = (gen_slot){0};
    return ATTO_GEN_OK;
}

atto_gen_status atto_gen_stage(atto_generation_registry *r, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked ? ATTO_GEN_INVALID : gen_stage_locked(r, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_stage_owned(atto_generation_registry *r, void *resource, atto_gen_dispose_fn dispose, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked || !dispose ? ATTO_GEN_INVALID : gen_stage_owned_locked(r, resource, dispose, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_stage_image(atto_generation_registry *r, void *image, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked ? ATTO_GEN_INVALID : gen_stage_owned_locked(r, image, NULL, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_stage_checked_image_v1(atto_generation_registry *r, void *image, const atto_image_descriptor_v1 *descriptor, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked && atto_image_compatible_v1(&r->baseline, descriptor) == ATTO_IMAGE_OK ? gen_stage_owned_locked(r, image, NULL, id) : ATTO_GEN_INVALID;
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_stage_checked_owned_v1(atto_generation_registry *r, void *image, atto_gen_dispose_fn dispose, const atto_image_descriptor_v1 *descriptor, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked && dispose && atto_image_compatible_v1(&r->baseline, descriptor) == ATTO_IMAGE_OK ? gen_stage_owned_locked(r, image, dispose, id) : ATTO_GEN_INVALID;
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_owned_resource(atto_generation_registry *r, atto_gen_lease lease, void **out)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_owned_resource_locked(r, lease, out);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_image_for_lease(atto_generation_registry *r, atto_gen_lease lease, void **out)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_owned_resource_locked(r, lease, out);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_collect_image(atto_generation_registry *r, uint64_t id, void **out)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_collect_image_locked(r, id, out);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_publish(atto_generation_registry *r, uint64_t id, uint64_t expected_epoch)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_publish_locked(r, id, expected_epoch);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_clear(atto_generation_registry *r, uint64_t expected_epoch)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_clear_locked(r, expected_epoch);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_acquire(atto_generation_registry *r, atto_gen_lease *lease, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_acquire_locked(r, lease, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_retain(atto_generation_registry *r, atto_gen_lease parent, atto_gen_lease *lease, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_retain_locked(r, parent, lease, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_pin(atto_generation_registry *r, uint64_t id, atto_gen_lease *lease)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_pin_locked(r, id, lease);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_pin_for_schema(atto_generation_registry *r, uint64_t id, uint64_t schema, atto_gen_lease *lease)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = !schema || (r->checked && schema != r->baseline.state_schema_id) ? ATTO_GEN_INVALID : gen_pin_locked(r, id, lease);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_release(atto_generation_registry *r, atto_gen_lease lease)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_release_locked(r, lease);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_retire(atto_generation_registry *r, uint64_t id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_retire_locked(r, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_collect_begin(atto_generation_registry *r, uint64_t id, atto_disposal *job)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_collect_begin_locked(r, id, job);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_collect_end(atto_generation_registry *r, uint64_t id, const atto_disposal *job, int result)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_collect_end_locked(r, id, job, result);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_current(const atto_generation_registry *r, uint64_t *id, uint64_t *epoch)
{
    if (!r) return ATTO_GEN_INVALID;
    atto_generation_registry *mutable = (atto_generation_registry *)r;
    lock_registry(mutable);
    atto_gen_status s = gen_current_locked(r, id, epoch);
    unlock_registry(mutable);
    return s;
}

atto_gen_status atto_gen_collect(atto_generation_registry *r, uint64_t id)
{
    atto_disposal job;
    atto_gen_status s = atto_gen_collect_begin(r, id, &job);
    if (s != ATTO_GEN_OK) return s;
    int result = job.dispose ? job.dispose(job.resource) : 0;
    return atto_gen_collect_end(r, id, &job, result);
}
