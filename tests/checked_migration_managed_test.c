#include "atto_migration.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
typedef struct { atto_generation_registry *r; uint64_t id; unsigned calls; uint64_t delta; } image;
static int dispose(void *p)
{
    image *i = p;
    CHECK(atto_gen_collect(i->r, i->id) == ATTO_GEN_BUSY);
    return ++i->calls == 1;
}
static void snapshot(atto_actor_cell *c, uint64_t g, uint64_t rev, uint64_t value)
{
    uint64_t actual, schema, revision, data;
    CHECK(atto_cell_snapshot(c, &actual, &schema, &revision) == ATTO_MIG_OK);
    CHECK(actual == g && schema == 10 && revision == rev);
    CHECK(atto_cell_read(c, 0, &data, sizeof data) == ATTO_MIG_OK && data == value);
}
static atto_mig_status dispatch(void *p, atto_actor_cell *c, void *ctx)
{
    image *i = p;
    CHECK(i == ctx && !i->calls);
    uint64_t g, schema, rev, value;
    atto_mig_ticket t = {0};
    CHECK(atto_cell_snapshot(c, &g, &schema, &rev) == ATTO_MIG_OK && g == i->id);
    CHECK(atto_mig_prepare(c, rev, g, schema, &t) == ATTO_MIG_BUSY && !t.serial);
    CHECK(atto_cell_destroy(c) == ATTO_MIG_BUSY);
    CHECK(atto_cell_dispatch(c, schema, dispatch, ctx) == ATTO_MIG_BUSY);
    CHECK(atto_cell_read(c, 0, &value, sizeof value) == ATTO_MIG_OK);
    value += i->delta;
    return atto_cell_write(c, 0, &value, sizeof value);
}
int main(void)
{
    const atto_image_descriptor_v1 d = {ATTO_IMAGE_MAGIC_V1, ATTO_IMAGE_ABI_V1, 1, 10, 20, 0, 30};
    for (unsigned n = 0; n < 256; ++n) {
        atto_generation_registry *r = atto_gen_create_checked_v1(&d); CHECK(r);
        image a = {.r=r,.delta=1}, b = {.r=r,.delta=10}, back = {.r=r,.delta=1};
        CHECK(atto_gen_stage_checked_owned_v1(r, &a, dispose, &d, &a.id) == ATTO_GEN_OK);
        CHECK(atto_gen_stage_checked_owned_v1(r, &b, dispose, &d, &b.id) == ATTO_GEN_OK);
        CHECK(atto_gen_publish(r, a.id, 0) == ATTO_GEN_OK);
        atto_arena *initial = atto_arena_create(16); CHECK(initial);
        size_t offset; uint64_t value = 42;
        CHECK(atto_arena_alloc(initial, sizeof value, 8, &offset) == ATTO_ARENA_OK && offset == 0);
        CHECK(atto_arena_write(initial, 0, &value, sizeof value) == ATTO_ARENA_OK);
        CHECK(!atto_cell_create_pinned(r, a.id, 11, initial));
        atto_actor_cell *c = atto_cell_create_pinned(r, a.id, 10, initial); CHECK(c);
        atto_arena_destroy(initial);
        atto_mig_ticket t = {0};
        CHECK(atto_mig_prepare(c, 0, b.id, 11, &t) == ATTO_MIG_INVALID && !t.serial);
        CHECK(atto_mig_prepare(c, 1, b.id, 10, &t) == ATTO_MIG_STALE && !t.serial);
        CHECK(atto_mig_prepare(c, 0, b.id, 10, &t) == ATTO_MIG_OK);
        value = 99;
        CHECK(atto_mig_write(c, t, 0, &value, sizeof value) == ATTO_MIG_OK);
        CHECK(atto_cell_write(c, 0, &value, sizeof value) == ATTO_MIG_BUSY);
        CHECK(atto_cell_dispatch(c, 10, dispatch, &a) == ATTO_MIG_BUSY);
        CHECK(atto_mig_write(c, t, 8, &value, sizeof value) == ATTO_MIG_INVALID);
        CHECK(atto_mig_commit(c, t) == ATTO_MIG_FAILED);
        snapshot(c, a.id, 0, 42);
        CHECK(atto_mig_abort(c, t) == ATTO_MIG_OK);
        CHECK(atto_mig_commit(c, t) == ATTO_MIG_STALE);
        CHECK(atto_cell_dispatch(c, 10, dispatch, &a) == ATTO_MIG_OK);
        snapshot(c, a.id, 0, 43);
        CHECK(atto_mig_prepare(c, 0, b.id, 10, &t) == ATTO_MIG_OK);
        value = 100;
        CHECK(atto_mig_write(c, t, 0, &value, sizeof value) == ATTO_MIG_OK);
        CHECK(atto_gen_publish(r, b.id, 1) == ATTO_GEN_OK);
        CHECK(atto_gen_retire(r, a.id) == ATTO_GEN_OK);
        CHECK(atto_gen_collect(r, a.id) == ATTO_GEN_BUSY && !a.calls);
        snapshot(c, a.id, 0, 43);
        CHECK(atto_mig_commit(c, t) == ATTO_MIG_OK);
        snapshot(c, b.id, 1, 100);
        CHECK(atto_gen_collect(r, a.id) == ATTO_GEN_DISPOSE_FAILED && a.calls == 1);
        CHECK(atto_gen_collect(r, a.id) == ATTO_GEN_OK && a.calls == 2);
        CHECK(atto_cell_dispatch(c, 10, dispatch, &b) == ATTO_MIG_OK);
        snapshot(c, b.id, 1, 110);
        /* Restore prior code as a fresh identity, preserving current state. */
        CHECK(atto_gen_stage_checked_owned_v1(r, &back, dispose, &d, &back.id) == ATTO_GEN_OK && back.id > b.id);
        CHECK(atto_mig_prepare(c, 1, back.id, 10, &t) == ATTO_MIG_OK);
        CHECK(atto_gen_publish(r, back.id, 2) == ATTO_GEN_OK && atto_gen_retire(r, b.id) == ATTO_GEN_OK);
        CHECK(atto_gen_collect(r, b.id) == ATTO_GEN_BUSY);
        CHECK(atto_mig_commit(c, t) == ATTO_MIG_OK);
        snapshot(c, back.id, 2, 110);
        CHECK(atto_gen_collect(r, b.id) == ATTO_GEN_DISPOSE_FAILED);
        CHECK(atto_gen_collect(r, b.id) == ATTO_GEN_OK);
        CHECK(atto_cell_dispatch(c, 10, dispatch, &back) == ATTO_MIG_OK);
        snapshot(c, back.id, 2, 111);
        CHECK(atto_gen_clear(r, 3) == ATTO_GEN_OK && atto_gen_retire(r, back.id) == ATTO_GEN_OK);
        CHECK(atto_gen_collect(r, back.id) == ATTO_GEN_BUSY);
        CHECK(atto_cell_destroy(c) == ATTO_MIG_OK);
        CHECK(atto_gen_collect(r, back.id) == ATTO_GEN_DISPOSE_FAILED);
        CHECK(atto_gen_collect(r, back.id) == ATTO_GEN_OK);
        CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    }
    puts("256 managed migration, abort, dispatch and fresh-generation rollback rounds passed");
    return 0;
}
