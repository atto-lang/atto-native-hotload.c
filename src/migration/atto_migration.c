#include "atto_migration.h"
#include <stdlib.h>

struct atto_actor_cell {
    atto_arena *live, *candidate;
    uint64_t generation, schema, revision;
    uint64_t next_generation, next_schema, last_ticket;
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

atto_mig_status atto_cell_destroy(atto_actor_cell *c)
{
    if (!c) return ATTO_MIG_INVALID;
    if (c->candidate) return ATTO_MIG_BUSY;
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
                                 uint64_t *ticket)
{
    if (!c || !generation || !schema || !ticket) return ATTO_MIG_INVALID;
    if (c->candidate) return ATTO_MIG_BUSY;
    if (expected_revision != c->revision) return ATTO_MIG_STALE;
    if (c->revision == UINT64_MAX || c->last_ticket == UINT64_MAX)
        return ATTO_MIG_LIMIT;
    atto_arena *copy = atto_arena_clone(c->live);
    if (!copy) return ATTO_MIG_LIMIT;
    c->candidate = copy;
    c->next_generation = generation;
    c->next_schema = schema;
    *ticket = ++c->last_ticket;
    return ATTO_MIG_OK;
}

static atto_mig_status validate(const atto_actor_cell *c, uint64_t ticket)
{
    if (!c || !ticket) return ATTO_MIG_INVALID;
    if (!c->candidate || ticket != c->last_ticket) return ATTO_MIG_STALE;
    return ATTO_MIG_OK;
}

atto_mig_status atto_mig_write(atto_actor_cell *c, uint64_t ticket,
                               size_t offset, const void *src, size_t size)
{
    atto_mig_status s = validate(c, ticket);
    return s == ATTO_MIG_OK ?
        arena_status(atto_arena_write(c->candidate, offset, src, size)) : s;
}

atto_mig_status atto_mig_alloc(atto_actor_cell *c, uint64_t ticket,
                               size_t size, size_t alignment, size_t *offset)
{
    atto_mig_status s = validate(c, ticket);
    return s == ATTO_MIG_OK ?
        arena_status(atto_arena_alloc(c->candidate, size, alignment, offset)) : s;
}

atto_mig_status atto_mig_commit(atto_actor_cell *c, uint64_t ticket)
{
    atto_mig_status s = validate(c, ticket);
    if (s != ATTO_MIG_OK) return s;
    atto_arena *old = c->live;
    c->live = c->candidate;
    c->candidate = NULL;
    c->generation = c->next_generation;
    c->schema = c->next_schema;
    ++c->revision;
    atto_arena_destroy(old);
    return ATTO_MIG_OK;
}

atto_mig_status atto_mig_abort(atto_actor_cell *c, uint64_t ticket)
{
    atto_mig_status s = validate(c, ticket);
    if (s != ATTO_MIG_OK) return s;
    atto_arena_destroy(c->candidate);
    c->candidate = NULL;
    return ATTO_MIG_OK;
}
