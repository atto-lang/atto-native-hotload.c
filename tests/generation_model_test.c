#include "atto_generation.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Independent logical-ID model: no dependency on implementation slot layout. */
enum { STEPS = 4096, SEEDS = 64, READY = 1, RETIRED = 2 };
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "seed=%u step=%u line=%d: %s\n", seed, step, __LINE__, #x); exit(EXIT_FAILURE); } } while (0)
static uint32_t next(uint32_t *s)
{
    *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
    return *s;
}
static void run(unsigned seed)
{
    unsigned step = 0, count = 0, outstanding = 0;
    uint64_t active = 0, epoch = 0, last = 0, tickets = 0;
    unsigned char state[STEPS + 1] = {0};
    unsigned pins[STEPS + 1] = {0};
    uint64_t target[STEPS + 1] = {0};
    atto_gen_lease leases[STEPS + 1] = {{0}};
    uint32_t rng = seed;
    atto_generation_registry *r = atto_gen_create();
    CHECK(r != NULL);
    for (; step < STEPS; ++step) {
        unsigned op = next(&rng) % 9;
        uint64_t id = next(&rng) % (last + 2);
        uint64_t t = next(&rng) % (tickets + 2);
        /* Bias selection toward still-live objects, but retain stale-ID probes. */
        if (last && next(&rng) % 2) {
            for (uint64_t j = 1; j <= last; ++j) {
                uint64_t k = (id + j) % last + 1;
                if (state[k]) { id = k; break; }
            }
        }
        if (tickets && next(&rng) % 2) {
            for (uint64_t j = 1; j <= tickets; ++j) {
                uint64_t k = (t + j) % tickets + 1;
                if (target[k]) { t = k; break; }
            }
        }
        uint64_t expected = epoch + (next(&rng) % 4 == 0);
        uint64_t out = UINT64_MAX, observed_epoch = UINT64_MAX;
        atto_gen_status want, got;
        switch (op) {
        case 0: case 1:
            want = count == 8 ? ATTO_GEN_LIMIT : ATTO_GEN_OK;
            got = atto_gen_stage(r, &out);
            CHECK(got == want);
            if (want == ATTO_GEN_OK) { CHECK(out == ++last); state[last] = READY; ++count; }
            else CHECK(out == UINT64_MAX);
            break;
        case 2:
            want = expected != epoch ? ATTO_GEN_STALE :
                (!id || id > last || state[id] != READY || id == active) ? ATTO_GEN_INVALID : ATTO_GEN_OK;
            CHECK(atto_gen_publish(r, id, expected) == want);
            if (want == ATTO_GEN_OK) { active = id; ++epoch; }
            break;
        case 3:
            want = expected != epoch ? ATTO_GEN_STALE : !active ? ATTO_GEN_INVALID : ATTO_GEN_OK;
            CHECK(atto_gen_clear(r, expected) == want);
            if (want == ATTO_GEN_OK) { active = 0; ++epoch; }
            break;
        case 4: case 5: {
            atto_gen_lease lease = {NULL, UINT64_MAX};
            want = !active ? ATTO_GEN_INVALID : outstanding == 32 ? ATTO_GEN_LIMIT : ATTO_GEN_OK;
            CHECK(atto_gen_acquire(r, &lease, &out) == want);
            if (want == ATTO_GEN_OK) {
                CHECK(out == active && lease.owner == r && lease.ticket == ++tickets);
                leases[tickets] = lease; target[tickets] = active; ++pins[active]; ++outstanding;
            } else CHECK(out == UINT64_MAX && !lease.owner && lease.ticket == UINT64_MAX);
            break;
        }
        case 6: {
            atto_gen_lease lease = t && t <= tickets ? leases[t] : (atto_gen_lease){NULL, 0};
            want = !t || t > tickets ? ATTO_GEN_INVALID : target[t] ? ATTO_GEN_OK : ATTO_GEN_STALE;
            CHECK(atto_gen_release(r, lease) == want);
            if (want == ATTO_GEN_OK) { --pins[target[t]]; target[t] = 0; --outstanding; }
            break;
        }
        case 7:
            want = !id || id > last || state[id] != READY ? ATTO_GEN_INVALID : id == active ? ATTO_GEN_BUSY : ATTO_GEN_OK;
            CHECK(atto_gen_retire(r, id) == want);
            if (want == ATTO_GEN_OK) state[id] = RETIRED;
            break;
        default:
            want = !id || id > last || state[id] != RETIRED ? ATTO_GEN_INVALID : pins[id] ? ATTO_GEN_BUSY : ATTO_GEN_OK;
            CHECK(atto_gen_collect(r, id) == want);
            if (want == ATTO_GEN_OK) { state[id] = 0; --count; }
            break;
        }
        CHECK(atto_gen_current(r, &out, &observed_epoch) == ATTO_GEN_OK);
        CHECK(out == active && observed_epoch == epoch);
    }
    for (uint64_t t = 1; t <= tickets; ++t)
        if (target[t]) CHECK(atto_gen_release(r, leases[t]) == ATTO_GEN_OK);
    if (active) CHECK(atto_gen_clear(r, epoch) == ATTO_GEN_OK);
    for (uint64_t id = 1; id <= last; ++id) {
        if (state[id] == READY) CHECK(atto_gen_retire(r, id) == ATTO_GEN_OK);
        if (state[id]) CHECK(atto_gen_collect(r, id) == ATTO_GEN_OK);
    }
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
}
int main(void)
{
    for (unsigned seed = 1; seed <= SEEDS; ++seed) run(seed);
    printf("generation model: %u transitions passed\n", SEEDS * STEPS);
    return EXIT_SUCCESS;
}
