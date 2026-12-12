#include "atto_generation.h"
#include <stdlib.h>
#include <stdatomic.h>
#include <stdbool.h>

enum { GEN_CAP = 8, LEASE_CAP = 32 };
enum { FREE = 0, READY, ACTIVE, RETIRING };
typedef struct { uint64_t id; unsigned state, pins; void *image; } gen_slot;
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

atto_generation_registry *atto_gen_create_checked_v1(const atto_image_descriptor_v1 *baseline)
{
    if (atto_image_compatible_v1(baseline, baseline) != ATTO_IMAGE_OK ||
        !baseline->state_schema_id) return NULL;
    atto_generation_registry *r = atto_gen_create();
    if (r) {
        r->baseline = *baseline;
        r->checked = true;
    }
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
            r->gens[i] = (gen_slot){++r->last_id, READY, 0, NULL};
            *id = r->last_id;
            return ATTO_GEN_OK;
        }
    }
    return ATTO_GEN_LIMIT;
}

static atto_gen_status gen_stage_image_locked(atto_generation_registry *r, void *image, uint64_t *id)
{
    if (!r || !image || !id) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < GEN_CAP; ++i)
        if (r->gens[i].image == image) return ATTO_GEN_INVALID;
    atto_gen_status s = gen_stage_locked(r, id);
    if (s == ATTO_GEN_OK) find(r, *id)->image = image;
    return s;
}

static atto_gen_status gen_image_for_lease_locked(atto_generation_registry *r, atto_gen_lease lease, void **image)
{
    if (!r || !image || lease.owner != r || !lease.ticket) return ATTO_GEN_INVALID;
    for (unsigned i = 0; i < LEASE_CAP; ++i) {
        if (r->leases[i].ticket == lease.ticket) {
            void *handle = r->gens[r->leases[i].index].image;
            if (!handle) return ATTO_GEN_INVALID;
            *image = handle;
            return ATTO_GEN_OK;
        }
    }
    return ATTO_GEN_STALE;
}

static atto_gen_status gen_collect_image_locked(atto_generation_registry *r, uint64_t id, void **image)
{
    gen_slot *g = find(r, id);
    if (!image || !g || g->state != RETIRING || !g->image) return ATTO_GEN_INVALID;
    if (g->pins) return ATTO_GEN_BUSY;
    *image = g->image;
    *g = (gen_slot){0, FREE, 0, NULL};
    return ATTO_GEN_OK;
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

static atto_gen_status gen_pin_locked(atto_generation_registry *r, uint64_t id,
                             atto_gen_lease *lease)
{
    if (!r || !lease) return ATTO_GEN_INVALID;
    gen_slot *g = find(r, id);
    if (!g || (g->state != READY && g->state != ACTIVE))
        return ATTO_GEN_INVALID;
    if (r->last_ticket == UINT64_MAX) return ATTO_GEN_LIMIT;
    for (unsigned i = 0; i < LEASE_CAP; ++i) {
        if (!r->leases[i].ticket) {
            r->leases[i] = (lease_slot){++r->last_ticket, (unsigned)(g - r->gens)};
            ++g->pins;
            *lease = (atto_gen_lease){r, r->last_ticket};
            return ATTO_GEN_OK;
        }
    }
    return ATTO_GEN_LIMIT;
}

static atto_gen_status gen_acquire_locked(atto_generation_registry *r,
                                 atto_gen_lease *lease, uint64_t *id)
{
    if (!r || !lease || !id || !r->active) return ATTO_GEN_INVALID;
    atto_gen_status s = gen_pin_locked(r, r->active, lease);
    if (s == ATTO_GEN_OK) *id = r->active;
    return s;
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

static atto_gen_status gen_collect_locked(atto_generation_registry *r, uint64_t id)
{
    gen_slot *g = find(r, id);
    if (!g || g->state != RETIRING) return ATTO_GEN_INVALID;
    if (g->pins) return ATTO_GEN_BUSY;
    if (g->image) return ATTO_GEN_INVALID;
    *g = (gen_slot){0, FREE, 0, NULL};
    return ATTO_GEN_OK;
}

/* Bounded work under the gate; no host callbacks or loader calls. The gate
 * does not protect registry pointer lifetime, nor promise fair/RT progress. */
static void lock_registry(atto_generation_registry *r)
{
    while (atomic_exchange_explicit(&r->locked, true, memory_order_acquire)) { }
}

static void unlock_registry(atto_generation_registry *r)
{
    atomic_store_explicit(&r->locked, false, memory_order_release);
}

atto_gen_status atto_gen_stage(atto_generation_registry *r, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked ? ATTO_GEN_INVALID : gen_stage_locked(r, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_stage_image(atto_generation_registry *r, void *image, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked ? ATTO_GEN_INVALID : gen_stage_image_locked(r, image, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_image_for_lease(atto_generation_registry *r, atto_gen_lease lease, void **image)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_image_for_lease_locked(r, lease, image);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_collect_image(atto_generation_registry *r, uint64_t id, void **image)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_collect_image_locked(r, id, image);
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

atto_gen_status atto_gen_current(const atto_generation_registry *r, uint64_t *id, uint64_t *epoch)
{
    if (!r) return ATTO_GEN_INVALID;
    atto_generation_registry *mutable = (atto_generation_registry *)r;
    lock_registry(mutable);
    atto_gen_status s = gen_current_locked(r, id, epoch);
    unlock_registry(mutable);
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

atto_gen_status atto_gen_acquire(atto_generation_registry *r, atto_gen_lease *lease, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_acquire_locked(r, lease, id);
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

atto_gen_status atto_gen_collect(atto_generation_registry *r, uint64_t id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = gen_collect_locked(r, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_stage_checked_image_v1(atto_generation_registry *r, void *image,
    const atto_image_descriptor_v1 *descriptor, uint64_t *id)
{
    if (!r) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = ATTO_GEN_INVALID;
    if (r->checked && atto_image_compatible_v1(&r->baseline, descriptor) == ATTO_IMAGE_OK)
        s = gen_stage_image_locked(r, image, id);
    unlock_registry(r);
    return s;
}

atto_gen_status atto_gen_pin_for_schema(atto_generation_registry *r, uint64_t id,
    uint64_t schema, atto_gen_lease *lease)
{
    if (!r || !schema) return ATTO_GEN_INVALID;
    lock_registry(r);
    atto_gen_status s = r->checked && schema != r->baseline.state_schema_id ?
        ATTO_GEN_INVALID : gen_pin_locked(r, id, lease);
    unlock_registry(r);
    return s;
}
