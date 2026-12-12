#include "atto_migration.h"
#include <stdlib.h>

struct atto_actor_cell {
    atto_arena *live, *candidate;
    uint64_t generation, schema, revision;
    uint64_t next_generation, next_schema, last_ticket;
    int failed, dispatching;
    atto_generation_registry *registry;
    atto_gen_lease live_pin, candidate_pin;
};

static atto_mig_status arena_status(atto_arena_status s)
{
    return s == ATTO_ARENA_OK ? ATTO_MIG_OK :
           s == ATTO_ARENA_LIMIT ? ATTO_MIG_LIMIT : ATTO_MIG_INVALID;
}

atto_actor_cell *atto_cell_create(uint64_t generation, uint64_t schema,
                                 const atto_arena *initial)
{
    if (!generation || !schema || !initial) return NULL;
    atto_actor_cell *c = calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->live = atto_arena_clone(initial);
    if (!c->live) { free(c); return NULL; }
    c->generation = generation;
    c->schema = schema;
    return c;
}

atto_actor_cell *atto_cell_create_pinned(atto_generation_registry *registry,
                                        uint64_t generation, uint64_t schema,
                                        const atto_arena *initial)
{
    if (!registry) return NULL;
    atto_actor_cell *c = atto_cell_create(generation, schema, initial);
    if (!c) return NULL;
    if (atto_gen_pin_for_schema(registry, generation, schema, &c->live_pin) != ATTO_GEN_OK) {
        atto_cell_destroy(c);
        return NULL;
    }
    c->registry = registry;
    return c;
}

atto_mig_status atto_cell_destroy(atto_actor_cell *c)
{
    if (!c) return ATTO_MIG_INVALID;
    if (c->candidate || c->dispatching) return ATTO_MIG_BUSY;
    if (c->registry && atto_gen_release(c->registry, c->live_pin) != ATTO_GEN_OK)
        return ATTO_MIG_FAILED;
    atto_arena_destroy(c->live);
    free(c);
    return ATTO_MIG_OK;
}

atto_mig_status atto_cell_snapshot(const atto_actor_cell *c, uint64_t *g,
                                   uint64_t *s, uint64_t *r)
{
    if (!c || !g || !s || !r || g == s || g == r || s == r)
        return ATTO_MIG_INVALID;
    *g = c->generation;
    *s = c->schema;
    *r = c->revision;
    return ATTO_MIG_OK;
}

atto_mig_status atto_cell_read(const atto_actor_cell *c, size_t offset,
                               void *dst, size_t size)
{
    return c ? arena_status(atto_arena_read(c->live, offset, dst, size))
             : ATTO_MIG_INVALID;
}

atto_mig_status atto_cell_write(atto_actor_cell *c, size_t offset,
                                const void *src, size_t size)
{
    if (!c) return ATTO_MIG_INVALID;
    if (c->candidate) return ATTO_MIG_BUSY;
    return arena_status(atto_arena_write(c->live, offset, src, size));
}

atto_mig_status atto_mig_prepare(atto_actor_cell *c, uint64_t expected_revision,
                                 uint64_t generation, uint64_t schema,
                                 atto_mig_ticket *ticket)
{
    if (!c || !generation || !schema || !ticket) return ATTO_MIG_INVALID;
    if (c->candidate || c->dispatching) return ATTO_MIG_BUSY;
    if (expected_revision != c->revision) return ATTO_MIG_STALE;
    if (c->revision == UINT64_MAX || c->last_ticket == UINT64_MAX)
        return ATTO_MIG_LIMIT;
    atto_arena *copy = atto_arena_clone(c->live);
    if (!copy) return ATTO_MIG_LIMIT;
    if (c->registry) {
        atto_gen_status pin = atto_gen_pin_for_schema(c->registry, generation, schema, &c->candidate_pin);
        if (pin != ATTO_GEN_OK) {
            atto_arena_destroy(copy);
            return pin == ATTO_GEN_LIMIT ? ATTO_MIG_LIMIT : ATTO_MIG_INVALID;
        }
    }
    c->candidate = copy;
    c->next_generation = generation;
    c->next_schema = schema;
    c->failed = 0;
    *ticket = (atto_mig_ticket){c, ++c->last_ticket};
    return ATTO_MIG_OK;
}

static atto_mig_status validate(const atto_actor_cell *c, atto_mig_ticket ticket)
{
    if (!c || ticket.owner != c || !ticket.serial) return ATTO_MIG_INVALID;
    if (!c->candidate || ticket.serial != c->last_ticket) return ATTO_MIG_STALE;
    return ATTO_MIG_OK;
}

atto_mig_status atto_mig_write(atto_actor_cell *c, atto_mig_ticket ticket,
                               size_t offset, const void *src, size_t size)
{
    atto_mig_status s = validate(c, ticket);
    if (s != ATTO_MIG_OK) return s;
    if (c->failed) return ATTO_MIG_FAILED;
    s = arena_status(atto_arena_write(c->candidate, offset, src, size));
    if (s != ATTO_MIG_OK) c->failed = 1;
    return s;
}

atto_mig_status atto_mig_alloc(atto_actor_cell *c, atto_mig_ticket ticket,
                               size_t size, size_t alignment, size_t *offset)
{
    atto_mig_status s = validate(c, ticket);
    if (s != ATTO_MIG_OK) return s;
    if (c->failed) return ATTO_MIG_FAILED;
    s = arena_status(atto_arena_alloc(c->candidate, size, alignment, offset));
    if (s != ATTO_MIG_OK) c->failed = 1;
    return s;
}

atto_mig_status atto_mig_commit(atto_actor_cell *c, atto_mig_ticket ticket)
{
    atto_mig_status s = validate(c, ticket);
    if (s != ATTO_MIG_OK) return s;
    if (c->failed) return ATTO_MIG_FAILED;
    if (c->registry) {
        if (atto_gen_release(c->registry, c->live_pin) != ATTO_GEN_OK)
            return ATTO_MIG_FAILED;
        c->live_pin = c->candidate_pin;
        c->candidate_pin = (atto_gen_lease){0};
    }
    atto_arena *old = c->live;
    c->live = c->candidate;
    c->candidate = NULL;
    c->generation = c->next_generation;
    c->schema = c->next_schema;
    ++c->revision;
    atto_arena_destroy(old);
    return ATTO_MIG_OK;
}

atto_mig_status atto_mig_abort(atto_actor_cell *c, atto_mig_ticket ticket)
{
    atto_mig_status s = validate(c, ticket);
    if (s != ATTO_MIG_OK) return s;
    if (c->registry && atto_gen_release(c->registry, c->candidate_pin) != ATTO_GEN_OK)
        return ATTO_MIG_FAILED;
    c->candidate_pin = (atto_gen_lease){0};
    atto_arena_destroy(c->candidate);
    c->candidate = NULL;
    return ATTO_MIG_OK;
}

atto_mig_status atto_cell_dispatch(atto_actor_cell *c, uint64_t expected_schema,
                                   atto_dispatch_fn callback, void *context)
{
    if (!c || !c->registry || !expected_schema || !callback) return ATTO_MIG_INVALID;
    if (c->candidate || c->dispatching) return ATTO_MIG_BUSY;
    if (c->schema != expected_schema) return ATTO_MIG_STALE;
    void *image = NULL;
    if (atto_gen_image_for_lease(c->registry, c->live_pin, &image) != ATTO_GEN_OK)
        return ATTO_MIG_INVALID;
    c->dispatching = 1;
    atto_mig_status status = callback(image, c, context);
    c->dispatching = 0;
    return status;
}
