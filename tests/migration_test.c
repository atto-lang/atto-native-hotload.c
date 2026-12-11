#include "atto_migration.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)
int main(void)
{
    atto_arena *a = atto_arena_create(16);
    size_t off;
    unsigned char v = 42, observed = 0;
    uint64_t g, s, r;
    atto_mig_ticket first, second, foreign;
    CHECK(a && atto_arena_alloc(a, 1, 1, &off) == ATTO_ARENA_OK);
    CHECK(atto_arena_write(a, off, &v, 1) == ATTO_ARENA_OK);
    atto_actor_cell *c = atto_cell_create(1, 1, a);
    CHECK(c);
    atto_actor_cell *other = atto_cell_create(1, 1, a);
    CHECK(other);
    atto_arena_destroy(a);
    CHECK(atto_mig_prepare(c, 0, 2, 2, &first) == ATTO_MIG_OK);
    CHECK(atto_mig_prepare(other, 0, 3, 3, &foreign) == ATTO_MIG_OK);
    CHECK(foreign.serial == first.serial);
    CHECK(atto_mig_commit(c, foreign) == ATTO_MIG_INVALID);
    CHECK(atto_mig_abort(other, first) == ATTO_MIG_INVALID);
    CHECK(atto_mig_abort(other, foreign) == ATTO_MIG_OK);
    CHECK(atto_cell_destroy(other) == ATTO_MIG_OK);
    CHECK(atto_cell_destroy(c) == ATTO_MIG_BUSY);
    CHECK(atto_mig_prepare(c, 0, 3, 3, &second) == ATTO_MIG_BUSY);
    v = 99;
    CHECK(atto_cell_write(c, 0, &v, 1) == ATTO_MIG_BUSY);
    CHECK(atto_mig_write(c, first, 0, &v, 1) == ATTO_MIG_OK);
    CHECK(atto_mig_alloc(c, first, 16, 1, &off) == ATTO_MIG_LIMIT);
    CHECK(atto_cell_read(c, 0, &observed, 1) == ATTO_MIG_OK && observed == 42);
    CHECK(atto_mig_commit(c, first) == ATTO_MIG_FAILED);
    CHECK(atto_mig_write(c, first, 0, &v, 1) == ATTO_MIG_FAILED);
    CHECK(atto_mig_abort(c, first) == ATTO_MIG_OK);
    CHECK(atto_cell_snapshot(c, &g, &s, &r) == ATTO_MIG_OK && g == 1 && s == 1 && r == 0);
    CHECK(atto_cell_read(c, 0, &observed, 1) == ATTO_MIG_OK && observed == 42);
    CHECK(atto_mig_prepare(c, 0, 2, 2, &second) == ATTO_MIG_OK && second.serial > first.serial);
    CHECK(atto_mig_commit(c, first) == ATTO_MIG_STALE);
    CHECK(atto_mig_abort(c, first) == ATTO_MIG_STALE);
    CHECK(atto_mig_write(c, first, 0, &v, 1) == ATTO_MIG_STALE);
    CHECK(atto_mig_alloc(c, second, 1, 1, &off) == ATTO_MIG_OK && off == 1);
    CHECK(atto_mig_write(c, second, off, &v, 1) == ATTO_MIG_OK);
    CHECK(atto_cell_read(c, 1, &observed, 1) == ATTO_MIG_INVALID);
    CHECK(atto_mig_commit(c, second) == ATTO_MIG_OK);
    CHECK(atto_cell_snapshot(c, &g, &s, &r) == ATTO_MIG_OK && g == 2 && s == 2 && r == 1);
    CHECK(atto_cell_read(c, 0, &observed, 1) == ATTO_MIG_OK && observed == 42);
    CHECK(atto_cell_read(c, 1, &observed, 1) == ATTO_MIG_OK && observed == 99);
    CHECK(atto_mig_commit(c, second) == ATTO_MIG_STALE);
    CHECK(atto_mig_prepare(c, 0, 1, 1, &first) == ATTO_MIG_STALE);
    CHECK(atto_cell_destroy(c) == ATTO_MIG_OK);
    puts("migration transaction checks passed");
    return EXIT_SUCCESS;
}
