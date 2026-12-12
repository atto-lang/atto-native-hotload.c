#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(EXIT_FAILURE); } } while (0)

typedef struct { unsigned *calls; unsigned value; } resource;
static int dispose(void *ptr)
{
    resource *r = ptr;
    if (++*r->calls == 1) return 1;
    free(r);
    return 0;
}

int main(void)
{
    for (unsigned i = 0; i < 128; ++i) {
        unsigned calls = 0;
        resource *old = malloc(sizeof *old);
        CHECK(old);
        *old = (resource){&calls, i};
        atto_generation_registry *r = atto_gen_create();
        CHECK(r);
        uint64_t a, b, id = 0;
        atto_gen_lease parent, child, current, unused = {0};
        void *out = NULL;
        CHECK(atto_gen_stage_owned(r, old, dispose, &a) == ATTO_GEN_OK);
        CHECK(atto_gen_publish(r, a, 0) == ATTO_GEN_OK);
        CHECK(atto_gen_acquire(r, &parent, &id) == ATTO_GEN_OK && id == a);
        CHECK(atto_gen_stage(r, &b) == ATTO_GEN_OK);
        CHECK(atto_gen_publish(r, b, 1) == ATTO_GEN_OK);
        CHECK(atto_gen_retire(r, a) == ATTO_GEN_OK);
        CHECK(atto_gen_retain(r, parent, &child, &id) == ATTO_GEN_OK && id == a);
        CHECK(atto_gen_release(r, parent) == ATTO_GEN_OK);
        CHECK(atto_gen_acquire(r, &current, &id) == ATTO_GEN_OK && id == b);
        CHECK(atto_gen_collect(r, a) == ATTO_GEN_BUSY && calls == 0);
        CHECK(atto_gen_owned_resource(r, child, &out) == ATTO_GEN_OK && out == old);
        CHECK(((resource *)out)->value == i);
        CHECK(atto_gen_owned_resource(r, parent, &out) == ATTO_GEN_STALE && out == old);
        CHECK(atto_gen_owned_resource(r, current, &out) == ATTO_GEN_INVALID && out == old);
        CHECK(atto_gen_release(r, child) == ATTO_GEN_OK);
        out = NULL;
        CHECK(atto_gen_collect(r, a) == ATTO_GEN_DISPOSE_FAILED && calls == 1);
        id = 999;
        CHECK(atto_gen_stage_owned(r, old, dispose, &id) == ATTO_GEN_INVALID && id == 999);
        CHECK(atto_gen_retain(r, child, &unused, &id) == ATTO_GEN_STALE && id == 999);
        CHECK(atto_gen_owned_resource(r, child, &out) == ATTO_GEN_STALE && out == NULL);
        CHECK(atto_gen_collect(r, a) == ATTO_GEN_OK && calls == 2);
        CHECK(atto_gen_collect(r, a) == ATTO_GEN_INVALID && calls == 2);
        CHECK(atto_gen_release(r, current) == ATTO_GEN_OK);
        CHECK(atto_gen_clear(r, 2) == ATTO_GEN_OK);
        CHECK(atto_gen_retire(r, b) == ATTO_GEN_OK);
        CHECK(atto_gen_collect(r, b) == ATTO_GEN_OK);
        CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    }
    puts("128 derived-owned lease cutovers and disposal retries passed");
    return EXIT_SUCCESS;
}
