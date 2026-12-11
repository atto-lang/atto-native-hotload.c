#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>

/* Exhaust all order-preserving schedules of two four-step readers and a
 * four-step publisher. Each ledger call is serialized by the scheduler;
 * this models suspended holders, not unsynchronized parallel C calls. */
enum { CLIENTS = 3, PER_CLIENT = 4, STEPS = CLIENTS * PER_CLIENT };
static unsigned schedule[STEPS], used[CLIENTS];
static unsigned long schedules, checks;
#define CHECK(x) do { ++checks; if (!(x)) { fprintf(stderr, "schedule %lu line %d: %s\n", schedules, __LINE__, #x); exit(EXIT_FAILURE); } } while (0)

static void replay(void)
{
    atto_generation_registry *r = atto_gen_create();
    uint64_t old, next, active, epoch, actual, observed;
    uint64_t held[2] = {0, 0};
    atto_gen_lease lease[2] = {{0}, {0}};
    unsigned pc[CLIENTS] = {0};
    unsigned retiring = 0, collected = 0;
    CHECK(r != NULL);
    CHECK(atto_gen_stage(r, &old) == ATTO_GEN_OK);
    CHECK(atto_gen_stage(r, &next) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, old, 0) == ATTO_GEN_OK);
    active = old; epoch = 1;
    for (unsigned i = 0; i < STEPS; ++i) {
        unsigned c = schedule[i], op = pc[c]++;
        if (c < 2) {
            switch (op) {
            case 0:
                CHECK(atto_gen_acquire(r, &lease[c], &held[c]) == ATTO_GEN_OK);
                CHECK(held[c] == active);
                break;
            case 1:
                /* A suspended old-generation holder prevents collection. */
                if (held[c] == old && retiring) {
                    CHECK(!collected);
                    CHECK(atto_gen_collect(r, old) == ATTO_GEN_BUSY);
                }
                break;
            case 2:
                CHECK(atto_gen_release(r, lease[c]) == ATTO_GEN_OK);
                held[c] = 0;
                break;
            case 3:
                CHECK(atto_gen_release(r, lease[c]) == ATTO_GEN_STALE);
                break;
            }
        } else {
            switch (op) {
            case 0:
                CHECK(atto_gen_publish(r, next, epoch) == ATTO_GEN_OK);
                active = next; ++epoch;
                break;
            case 1:
                CHECK(atto_gen_retire(r, old) == ATTO_GEN_OK);
                retiring = 1;
                break;
            case 2: {
                unsigned pinned = held[0] == old || held[1] == old;
                CHECK(atto_gen_collect(r, old) == (pinned ? ATTO_GEN_BUSY : ATTO_GEN_OK));
                collected = !pinned;
                break;
            }
            case 3:
                CHECK(atto_gen_publish(r, old, epoch - 1) == ATTO_GEN_STALE);
                CHECK(atto_gen_publish(r, old, epoch) == ATTO_GEN_INVALID);
                break;
            }
        }
        CHECK(atto_gen_current(r, &actual, &observed) == ATTO_GEN_OK);
        CHECK(actual == active && observed == epoch);
        CHECK(!collected || (held[0] != old && held[1] != old));
    }
    if (!collected) CHECK(atto_gen_collect(r, old) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, old) == ATTO_GEN_INVALID);
    CHECK(atto_gen_clear(r, epoch) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, next) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, next) == ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    ++schedules;
}
static void enumerate(unsigned depth)
{
    if (depth == STEPS) { replay(); return; }
    for (unsigned c = 0; c < CLIENTS; ++c) {
        if (used[c] == PER_CLIENT) continue;
        schedule[depth] = c; ++used[c];
        enumerate(depth + 1);
        --used[c];
    }
}
int main(void)
{
    enumerate(0);
    CHECK(schedules == 34650UL);
    printf("serialized lease schedules: %lu; assertions: %lu\n", schedules, checks);
    return EXIT_SUCCESS;
}
