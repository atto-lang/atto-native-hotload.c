#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)
static int derived_leases(void)
{
    atto_generation_registry *r = atto_gen_create(), *other = atto_gen_create();
    uint64_t a, b, id, epoch;
    atto_gen_lease parent, child, grandchild, sentinel = {0}, slots[29];
    CHECK(r && other);
    CHECK(atto_gen_stage(r, &a) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, a, 0) == ATTO_GEN_OK);
    CHECK(atto_gen_acquire(r, &parent, &id) == ATTO_GEN_OK && id == a);
    CHECK(atto_gen_stage(r, &b) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, b, 1) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, a) == ATTO_GEN_OK);
    CHECK(atto_gen_retain(r, parent, &child, &id) == ATTO_GEN_OK && id == a);
    CHECK(child.ticket != parent.ticket);
    CHECK(atto_gen_retain(r, child, &grandchild, &id) == ATTO_GEN_OK && id == a);
    CHECK(grandchild.ticket != child.ticket);
    for (unsigned i = 0; i < 29; ++i)
        CHECK(atto_gen_retain(r, parent, &slots[i], &id) == ATTO_GEN_OK && id == a);
    id = 999;
    CHECK(atto_gen_retain(r, parent, &sentinel, &id) == ATTO_GEN_LIMIT);
    CHECK(!sentinel.owner && !sentinel.ticket && id == 999);
    CHECK(atto_gen_retain(other, parent, &sentinel, &id) == ATTO_GEN_INVALID);
    CHECK(!sentinel.owner && !sentinel.ticket && id == 999);
    CHECK(atto_gen_release(r, parent) == ATTO_GEN_OK);
    CHECK(atto_gen_retain(r, parent, &sentinel, &id) == ATTO_GEN_STALE);
    CHECK(!sentinel.owner && !sentinel.ticket && id == 999);
    CHECK(atto_gen_release(r, child) == ATTO_GEN_OK);
    for (unsigned i = 0; i < 29; ++i)
        CHECK(atto_gen_release(r, slots[i]) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, a) == ATTO_GEN_BUSY);
    CHECK(atto_gen_release(r, grandchild) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, a) == ATTO_GEN_OK);
    CHECK(atto_gen_retain(r, grandchild, &sentinel, &id) == ATTO_GEN_STALE);
    CHECK(!sentinel.owner && !sentinel.ticket && id == 999);
    CHECK(atto_gen_current(r, &id, &epoch) == ATTO_GEN_OK && id == b && epoch == 2);
    CHECK(atto_gen_clear(r, epoch) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, b) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, b) == ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    CHECK(atto_gen_destroy(other) == ATTO_GEN_OK);
    return EXIT_SUCCESS;
}

int main(void)
{
    CHECK(derived_leases() == EXIT_SUCCESS);
    atto_generation_registry *r = atto_gen_create(), *other = atto_gen_create();
    uint64_t a, b, c, id, epoch;
    atto_gen_lease old, newer, leases[32];
    CHECK(r && other);
    CHECK(atto_gen_acquire(r, &old, &id) == ATTO_GEN_INVALID);
    CHECK(atto_gen_stage(r, &a) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, a, 0) == ATTO_GEN_OK);
    CHECK(atto_gen_acquire(r, &old, &id) == ATTO_GEN_OK && id == a);
    CHECK(atto_gen_stage(r, &b) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, b, 0) == ATTO_GEN_STALE);
    CHECK(atto_gen_current(r, &id, &epoch) == ATTO_GEN_OK && id == a && epoch == 1);
    CHECK(atto_gen_publish(r, b, 1) == ATTO_GEN_OK);
    CHECK(atto_gen_acquire(r, &newer, &id) == ATTO_GEN_OK && id == b);
    CHECK(atto_gen_publish(r, a, 2) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, b) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, b) == ATTO_GEN_BUSY);
    CHECK(atto_gen_release(other, newer) == ATTO_GEN_INVALID);
    CHECK(atto_gen_release(r, newer) == ATTO_GEN_OK);
    CHECK(atto_gen_release(r, newer) == ATTO_GEN_STALE);
    CHECK(atto_gen_collect(r, b) == ATTO_GEN_OK);
    CHECK(atto_gen_stage(r, &c) == ATTO_GEN_OK && c > b);
    CHECK(atto_gen_publish(r, b, 3) == ATTO_GEN_INVALID);
    CHECK(atto_gen_publish(r, c, 3) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, a) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, a) == ATTO_GEN_BUSY);
    CHECK(atto_gen_release(r, old) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, a) == ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_BUSY);
    CHECK(atto_gen_retire(r, c) == ATTO_GEN_BUSY);
    for (unsigned i = 0; i < 32; ++i)
        CHECK(atto_gen_acquire(r, &leases[i], &id) == ATTO_GEN_OK && id == c);
    CHECK(atto_gen_acquire(r, &old, &id) == ATTO_GEN_LIMIT);
    for (unsigned i = 0; i < 32; ++i)
        CHECK(atto_gen_release(r, leases[i]) == ATTO_GEN_OK);
    CHECK(atto_gen_clear(r, 3) == ATTO_GEN_STALE);
    CHECK(atto_gen_clear(r, 4) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, c) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, c) == ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    CHECK(atto_gen_destroy(other) == ATTO_GEN_OK);
    puts("generation lifecycle checks passed");
    return EXIT_SUCCESS;
}
