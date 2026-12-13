#include "atto_migration.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)
int main(void)
{
    atto_image_descriptor_v1 d = {ATTO_IMAGE_MAGIC_V1, 1, 1, 17, 23, 0, 31};
    atto_generation_registry *r = atto_gen_create_checked_v1(&d);
    atto_arena *a = atto_arena_create(8);
    CHECK(r && a);
    int images[2];
    uint64_t v1, v2, g, s, rev;
    size_t off;
    unsigned char value = 42, out = 0;
    atto_mig_ticket t = {0};
    CHECK(atto_arena_alloc(a, 1, 1, &off) == ATTO_ARENA_OK);
    CHECK(atto_arena_write(a, off, &value, 1) == ATTO_ARENA_OK);
    CHECK(atto_gen_stage_checked_image_v1(r, &images[0], &d, &v1) == ATTO_GEN_OK);
    CHECK(atto_gen_stage_checked_image_v1(r, &images[1], &d, &v2) == ATTO_GEN_OK);
    CHECK(!atto_cell_create_pinned(r, v1, 18, a));
    atto_actor_cell *c = atto_cell_create_pinned(r, v1, 17, a);
    CHECK(c);
    atto_arena_destroy(a);
    CHECK(atto_mig_prepare(c, 0, v2, 18, &t) == ATTO_MIG_INVALID && !t.serial);
    CHECK(atto_cell_snapshot(c, &g, &s, &rev) == ATTO_MIG_OK && g == v1 && s == 17 && rev == 0);
    CHECK(atto_cell_read(c, 0, &out, 1) == ATTO_MIG_OK && out == 42);
    CHECK(atto_mig_prepare(c, 0, v2, 17, &t) == ATTO_MIG_OK);
    CHECK(atto_mig_commit(c, t) == ATTO_MIG_OK);
    CHECK(atto_cell_snapshot(c, &g, &s, &rev) == ATTO_MIG_OK && g == v2 && s == 17 && rev == 1);
    CHECK(atto_cell_read(c, 0, &out, 1) == ATTO_MIG_OK && out == 42);
    CHECK(atto_cell_destroy(c) == ATTO_MIG_OK);
    void *image = NULL;
    CHECK(atto_gen_retire(r, v1) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(r, v1, &image) == ATTO_GEN_OK && image == &images[0]);
    CHECK(atto_gen_retire(r, v2) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(r, v2, &image) == ATTO_GEN_OK && image == &images[1]);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    puts("checked actor cell admission passed");
    return EXIT_SUCCESS;
}
