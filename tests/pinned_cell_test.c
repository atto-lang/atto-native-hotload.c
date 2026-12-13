#include "atto_migration.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)

int main(void)
{
    atto_generation_registry *r = atto_gen_create();
    atto_arena *a = atto_arena_create(8);
    uint64_t v1, v2, v3, g, s, rev;
    size_t off;
    unsigned char value = 42, out = 0;
    atto_mig_ticket ticket;
    CHECK(r && a);
    CHECK(atto_arena_alloc(a, 1, 1, &off) == ATTO_ARENA_OK);
    CHECK(atto_arena_write(a, off, &value, 1) == ATTO_ARENA_OK);
    CHECK(atto_gen_stage(r, &v1) == ATTO_GEN_OK);
    CHECK(atto_gen_stage(r, &v2) == ATTO_GEN_OK);
    CHECK(atto_gen_stage(r, &v3) == ATTO_GEN_OK);
    CHECK(!atto_cell_create_pinned(r, UINT64_MAX, 1, a));
    atto_actor_cell *c = atto_cell_create_pinned(r, v1, 1, a);
    CHECK(c);
    atto_arena_destroy(a);
    CHECK(atto_gen_retire(r, v1) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, v1) == ATTO_GEN_BUSY);
    CHECK(atto_mig_prepare(c, 0, v2, 2, &ticket) == ATTO_MIG_OK);
    CHECK(atto_gen_retire(r, v2) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, v2) == ATTO_GEN_BUSY);
    value = 99;
    CHECK(atto_mig_write(c, ticket, 0, &value, 1) == ATTO_MIG_OK);
    CHECK(atto_mig_abort(c, ticket) == ATTO_MIG_OK);
    CHECK(atto_gen_collect(r, v2) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, v1) == ATTO_GEN_BUSY);
    CHECK(atto_cell_read(c, 0, &out, 1) == ATTO_MIG_OK && out == 42);
    CHECK(atto_mig_prepare(c, 0, v2, 2, &ticket) == ATTO_MIG_INVALID);
    atto_gen_lease holds[31];
    for (unsigned i = 0; i < 31; ++i)
        CHECK(atto_gen_pin(r, v3, &holds[i]) == ATTO_GEN_OK);
    CHECK(atto_mig_prepare(c, 0, v3, 3, &ticket) == ATTO_MIG_LIMIT);
    CHECK(atto_cell_snapshot(c, &g, &s, &rev) == ATTO_MIG_OK && g == v1 && s == 1 && rev == 0);
    for (unsigned i = 0; i < 31; ++i)
        CHECK(atto_gen_release(r, holds[i]) == ATTO_GEN_OK);
    CHECK(atto_mig_prepare(c, 0, v3, 3, &ticket) == ATTO_MIG_OK);
    CHECK(atto_mig_write(c, ticket, 0, &value, 1) == ATTO_MIG_OK);
    CHECK(atto_gen_retire(r, v3) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, v3) == ATTO_GEN_BUSY);
    CHECK(atto_mig_commit(c, ticket) == ATTO_MIG_OK);
    CHECK(atto_gen_collect(r, v1) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, v3) == ATTO_GEN_BUSY);
    CHECK(atto_cell_snapshot(c, &g, &s, &rev) == ATTO_MIG_OK && g == v3 && s == 3 && rev == 1);
    CHECK(atto_cell_read(c, 0, &out, 1) == ATTO_MIG_OK && out == 99);
    CHECK(atto_cell_destroy(c) == ATTO_MIG_OK);
    CHECK(atto_gen_collect(r, v3) == ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    puts("pinned cell lifecycle passed");
    return EXIT_SUCCESS;
}
