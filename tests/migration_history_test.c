#include "atto_migration.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Exhaustive short histories of the serialized, quiescent cell API.
 * Abstract state is independent of the runtime's allocation layout. */
enum { CAP = 4, DEPTH = 5, OPS = 10 };
static unsigned long histories, transitions, commits, aborts, failed_commits;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "history=%lu step=%u line=%d: %s\n", histories, i, __LINE__, #x); exit(EXIT_FAILURE); } } while (0)
static void run(unsigned long code)
{
    unsigned i = 0, pending = 0, poisoned = 0;
    size_t used = 1, next_used = 0, off = SIZE_MAX;
    unsigned char live[CAP] = {42}, next[CAP] = {0}, v = 42;
    uint64_t gen = 1, schema = 1, rev = 0, serial = 0, ng = 0, ns = 0;
    atto_mig_ticket ticket = {0};
    atto_arena *a = atto_arena_create(CAP);
    CHECK(a && atto_arena_alloc(a, 1, 1, &off) == ATTO_ARENA_OK && off == 0);
    CHECK(atto_arena_write(a, 0, &v, 1) == ATTO_ARENA_OK);
    atto_actor_cell *c = atto_cell_create(gen, schema, a);
    CHECK(c); atto_arena_destroy(a);
    for (; i < DEPTH; ++i, code /= OPS) {
        unsigned op = (unsigned)(code % OPS);
        atto_mig_status want, got;
        atto_mig_status valid = !serial ? ATTO_MIG_INVALID : !pending ? ATTO_MIG_STALE : ATTO_MIG_OK;
        v = (unsigned char)(80 + i);
        switch (op) {
        case 0: case 1: {
            uint64_t target = 2 + i;
            want = pending ? ATTO_MIG_BUSY : op == 1 ? ATTO_MIG_STALE : ATTO_MIG_OK;
            atto_mig_ticket t = {NULL, UINT64_MAX};
            got = atto_mig_prepare(c, rev + (op == 1), target, target + 10, &t);
            if (want == ATTO_MIG_OK) {
                pending = 1; poisoned = 0; ng = target; ns = target + 10;
                memcpy(next, live, CAP); next_used = used;
                CHECK(t.owner == c && t.serial == ++serial); ticket = t;
            } else CHECK(!t.owner && t.serial == UINT64_MAX);
            break;
        }
        case 2:
            want = pending ? ATTO_MIG_BUSY : ATTO_MIG_OK;
            got = atto_cell_write(c, 0, &v, 1);
            if (want == ATTO_MIG_OK) live[0] = v;
            break;
        case 3: case 4:
            want = valid != ATTO_MIG_OK ? valid : poisoned ? ATTO_MIG_FAILED : op == 4 ? ATTO_MIG_INVALID : ATTO_MIG_OK;
            got = atto_mig_write(c, ticket, op == 4 ? CAP : 0, &v, 1);
            if (want == ATTO_MIG_OK) next[0] = v;
            if (valid == ATTO_MIG_OK && op == 4) poisoned = 1;
            break;
        case 5:
            want = valid != ATTO_MIG_OK ? valid : poisoned ? ATTO_MIG_FAILED : next_used == CAP ? ATTO_MIG_LIMIT : ATTO_MIG_OK;
            off = SIZE_MAX;
            got = atto_mig_alloc(c, ticket, 1, 1, &off);
            if (want == ATTO_MIG_OK) { CHECK(off == next_used); next[next_used++] = 0; }
            else CHECK(off == SIZE_MAX);
            if (want == ATTO_MIG_LIMIT) poisoned = 1;
            break;
        case 6:
            want = valid != ATTO_MIG_OK ? valid : poisoned ? ATTO_MIG_FAILED : ATTO_MIG_OK;
            got = atto_mig_commit(c, ticket);
            if (want == ATTO_MIG_OK) { pending = 0; gen = ng; schema = ns; ++rev; used = next_used; memcpy(live, next, CAP); ++commits; }
            if (want == ATTO_MIG_FAILED) ++failed_commits;
            break;
        case 7:
            want = valid; got = atto_mig_abort(c, ticket);
            if (want == ATTO_MIG_OK) { pending = 0; ++aborts; }
            break;
        case 8:
            want = ATTO_MIG_INVALID;
            got = atto_mig_commit(c, (atto_mig_ticket){NULL, ticket.serial});
            break;
        default:
            want = serial > 1 ? ATTO_MIG_STALE : ATTO_MIG_INVALID;
            got = atto_mig_abort(c, (atto_mig_ticket){c, serial > 1 ? serial - 1 : 0});
            break;
        }
        CHECK(got == want);
        uint64_t g, s, r;
        CHECK(atto_cell_snapshot(c, &g, &s, &r) == ATTO_MIG_OK && g == gen && s == schema && r == rev);
        for (size_t k = 0; k < CAP; ++k) {
            unsigned char out = 255;
            CHECK(atto_cell_read(c, k, &out, 1) == (k < used ? ATTO_MIG_OK : ATTO_MIG_INVALID));
            CHECK(out == (k < used ? live[k] : 255));
        }
        ++transitions;
    }
    if (pending) CHECK(atto_mig_abort(c, ticket) == ATTO_MIG_OK);
    CHECK(atto_cell_destroy(c) == ATTO_MIG_OK);
    ++histories;
}
int main(void)
{
    unsigned long total = 1;
    for (unsigned i = 0; i < DEPTH; ++i) total *= OPS;
    for (unsigned long i = 0; i < total; ++i) run(i);
    if (histories != total || transitions != total * DEPTH || !commits || !aborts || !failed_commits) return EXIT_FAILURE;
    printf("migration histories=%lu transitions=%lu commits=%lu aborts=%lu failed_commits=%lu\n", histories, transitions, commits, aborts, failed_commits);
    return EXIT_SUCCESS;
}
