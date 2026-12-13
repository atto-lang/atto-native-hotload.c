#include "atto_migration.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); abort(); } } while (0)

typedef struct { atto_generation_registry *r; uint64_t target; unsigned calls; } context;
static atto_mig_status step(void *image, atto_actor_cell *cell, void *arg)
{
    context *ctx = arg;
    ++ctx->calls;
    uint64_t g, s, rev;
    atto_mig_ticket ticket;
    CHECK(atto_cell_snapshot(cell, &g, &s, &rev) == ATTO_MIG_OK);
    CHECK(atto_cell_destroy(cell) == ATTO_MIG_BUSY);
    CHECK(atto_mig_prepare(cell, rev, ctx->target, s, &ticket) == ATTO_MIG_BUSY);
    CHECK(atto_cell_dispatch(cell, s, step, arg) == ATTO_MIG_BUSY);
    void *symbol = dlsym(image, "atto_fixture_step");
    CHECK(symbol);
    int (*fn)(int);
    _Static_assert(sizeof(fn) == sizeof(symbol), "POSIX function pointer size");
    memcpy(&fn, &symbol, sizeof(fn));
    int value;
    CHECK(atto_cell_read(cell, 0, &value, sizeof value) == ATTO_MIG_OK);
    value = fn(value);
    CHECK(atto_cell_write(cell, 0, &value, sizeof value) == ATTO_MIG_OK);
    return ATTO_MIG_OK;
}
static void expect(atto_actor_cell *c, int expected)
{
    int out;
    CHECK(atto_cell_read(c, 0, &out, sizeof out) == ATTO_MIG_OK && out == expected);
}
int main(int argc, char **argv)
{
    CHECK(argc == 3);
    void *a = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    void *b = dlopen(argv[2], RTLD_NOW | RTLD_LOCAL);
    CHECK(a && b && a != b);
    atto_generation_registry *r = atto_gen_create();
    uint64_t v1, v2;
    CHECK(r && atto_gen_stage_image(r, a, &v1) == ATTO_GEN_OK);
    CHECK(atto_gen_stage_image(r, b, &v2) == ATTO_GEN_OK);
    atto_arena *arena = atto_arena_create(32);
    size_t off;
    int initial = 42;
    CHECK(arena && atto_arena_alloc(arena, sizeof initial, 1, &off) == ATTO_ARENA_OK);
    CHECK(atto_arena_write(arena, off, &initial, sizeof initial) == ATTO_ARENA_OK);
    atto_actor_cell *c = atto_cell_create_pinned(r, v1, 1, arena);
    CHECK(c);
    atto_arena_destroy(arena);
    context ctx = {r, v2, 0};
    CHECK(atto_cell_dispatch(c, 2, step, &ctx) == ATTO_MIG_STALE && ctx.calls == 0);
    CHECK(atto_gen_publish(r, v2, 0) == ATTO_GEN_OK);
    CHECK(atto_cell_dispatch(c, 1, step, &ctx) == ATTO_MIG_OK);
    expect(c, 43); /* cell's own generation, not global routing */
    atto_mig_ticket t;
    CHECK(atto_mig_prepare(c, 0, v2, 1, &t) == ATTO_MIG_OK);
    CHECK(atto_cell_dispatch(c, 1, step, &ctx) == ATTO_MIG_BUSY);
    CHECK(atto_mig_abort(c, t) == ATTO_MIG_OK);
    expect(c, 43);
    CHECK(atto_mig_prepare(c, 0, v2, 1, &t) == ATTO_MIG_OK);
    CHECK(atto_mig_commit(c, t) == ATTO_MIG_OK);
    CHECK(atto_cell_dispatch(c, 1, step, &ctx) == ATTO_MIG_OK);
    expect(c, 53);
    CHECK(atto_gen_publish(r, v1, 1) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, v2) == ATTO_GEN_OK);
    void *image = NULL;
    CHECK(atto_gen_collect_image(r, v2, &image) == ATTO_GEN_BUSY && !image);
    CHECK(atto_mig_prepare(c, 1, v1, 1, &t) == ATTO_MIG_OK);
    CHECK(atto_mig_commit(c, t) == ATTO_MIG_OK);
    CHECK(atto_gen_collect_image(r, v2, &image) == ATTO_GEN_OK && image == b);
    CHECK(dlclose(image) == 0);
    CHECK(atto_gen_clear(r, 2) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, v1) == ATTO_GEN_OK);
    CHECK(atto_cell_dispatch(c, 1, step, &ctx) == ATTO_MIG_OK);
    expect(c, 54); /* previously admitted cell remains executable after retirement */
    CHECK(ctx.calls == 3);
    CHECK(atto_gen_collect_image(r, v1, &image) == ATTO_GEN_BUSY);
    CHECK(atto_cell_destroy(c) == ATTO_MIG_OK);
    CHECK(atto_gen_collect_image(r, v1, &image) == ATTO_GEN_OK && image == a);
    CHECK(dlclose(image) == 0);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    puts("cell dispatch: 42 -> 43 -> 53 -> 54; reentry, schema and reclamation controls passed");
    return EXIT_SUCCESS;
}
