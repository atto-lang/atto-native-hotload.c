#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(EXIT_FAILURE); } } while (0)
enum { GENS = 8, PINS = 4, SLOTS = GENS * PINS, ROUNDS = 256 };
typedef struct { unsigned calls; unsigned label; } resource;
static int dispose(void *p)
{
    resource *r = p;
    CHECK(r->calls == 0);
    ++r->calls;
    return 0;
}
int main(void)
{
    for (unsigned round = 0; round < ROUNDS; ++round) {
        atto_generation_registry *r = atto_gen_create();
        CHECK(r);
        resource data[GENS] = {{0}};
        uint64_t ids[GENS], id, epoch = 0, next;
        atto_gen_lease leases[SLOTS], unused = {0};
        unsigned remaining[GENS] = {0};
        for (unsigned g = 0; g < GENS; ++g) {
            data[g].label = g;
            CHECK(atto_gen_stage_owned(r, &data[g], dispose, &ids[g]) == ATTO_GEN_OK);
            CHECK(atto_gen_publish(r, ids[g], epoch++) == ATTO_GEN_OK);
            if (g) CHECK(atto_gen_retire(r, ids[g - 1]) == ATTO_GEN_OK);
            CHECK(atto_gen_acquire(r, &leases[g * PINS], &id) == ATTO_GEN_OK && id == ids[g]);
            for (unsigned j = 1; j < PINS; ++j)
                CHECK(atto_gen_retain(r, leases[g * PINS + j - 1], &leases[g * PINS + j], &id) == ATTO_GEN_OK && id == ids[g]);
            remaining[g] = PINS;
        }
        id = 999;
        CHECK(atto_gen_stage(r, &id) == ATTO_GEN_LIMIT && id == 999);
        CHECK(atto_gen_acquire(r, &unused, &id) == ATTO_GEN_LIMIT && id == 999);
        CHECK(atto_gen_retain(r, leases[0], &unused, &id) == ATTO_GEN_LIMIT && id == 999);
        CHECK(!unused.owner && !unused.ticket);
        CHECK(atto_gen_clear(r, epoch++) == ATTO_GEN_OK);
        CHECK(atto_gen_retire(r, ids[GENS - 1]) == ATTO_GEN_OK);
        for (unsigned g = 0; g < GENS; ++g)
            CHECK(atto_gen_collect(r, ids[g]) == ATTO_GEN_BUSY && data[g].calls == 0);
        for (unsigned j = 0; j < SLOTS; ++j) {
            /* Every odd multiplier permutes all 32 slots. */
            unsigned k = (j * (2 * (round % 16) + 1) + round / 16) % SLOTS;
            unsigned g = k / PINS;
            void *out = NULL;
            CHECK(atto_gen_owned_resource(r, leases[k], &out) == ATTO_GEN_OK && out == &data[g]);
            CHECK(((resource *)out)->label == g && data[g].calls == 0);
            CHECK(atto_gen_release(r, leases[k]) == ATTO_GEN_OK);
            CHECK(atto_gen_release(r, leases[k]) == ATTO_GEN_STALE);
            id = 999;
            CHECK(atto_gen_retain(r, leases[k], &unused, &id) == ATTO_GEN_STALE && id == 999);
            --remaining[g];
            if (remaining[g]) {
                CHECK(atto_gen_collect(r, ids[g]) == ATTO_GEN_BUSY && data[g].calls == 0);
            } else {
                CHECK(atto_gen_collect(r, ids[g]) == ATTO_GEN_OK && data[g].calls == 1);
                CHECK(atto_gen_stage(r, &next) == ATTO_GEN_OK && next > ids[GENS - 1]);
                CHECK(atto_gen_publish(r, next, epoch++) == ATTO_GEN_OK);
                CHECK(atto_gen_acquire(r, &unused, &id) == ATTO_GEN_OK && id == next);
                CHECK(atto_gen_release(r, leases[k]) == ATTO_GEN_STALE);
                CHECK(atto_gen_release(r, unused) == ATTO_GEN_OK);
                unused = (atto_gen_lease){0};
                CHECK(atto_gen_clear(r, epoch++) == ATTO_GEN_OK);
                CHECK(atto_gen_retire(r, next) == ATTO_GEN_OK);
                CHECK(atto_gen_collect(r, next) == ATTO_GEN_OK);
                CHECK(atto_gen_collect(r, ids[g]) == ATTO_GEN_INVALID);
            }
        }
        for (unsigned g = 0; g < GENS; ++g) CHECK(data[g].calls == 1);
        CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    }
    puts("256 full-capacity rounds: 8192 leases, 2048 owned generations and 2048 slot reuses passed");
    return EXIT_SUCCESS;
}
