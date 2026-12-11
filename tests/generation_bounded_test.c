#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Bounded abstract-state exploration, with a public-API replay of one
 * representative path per state and every enabled or rejected operation.
 * Bounds are search limits, not runtime capacity limits. */
enum { IDS = 2, TICKETS = 2, EPOCHS = 4, MAX_NODES = 20000 };
enum { LAST, TICKET, ACTIVE, EPOCH, G1, G2, L1, L2, WIDTH };
enum { READY = 1, RETIRED = 2 };
enum { STAGE, PUBLISH, STALE_PUBLISH, CLEAR, STALE_CLEAR, ACQUIRE,
       RELEASE, RETIRE, COLLECT, OPS };
typedef struct { unsigned char v[WIDTH]; } state;
typedef struct { unsigned op, id; } action;
typedef struct { state s; unsigned parent; action via; } node;
static node nodes[MAX_NODES];
static unsigned count = 1, checked = 0;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "node=%u op=%u id=%u line=%d: %s\n", n, a.op, a.id, __LINE__, #x); exit(EXIT_FAILURE); } } while (0)

static unsigned gen(state s, unsigned id) { return id ? s.v[G1+id-1] : 0; }
static int pinned(state s, unsigned id) { return id && (s.v[L1] == id || s.v[L2] == id); }
static int bounded(state s, action a)
{
    return !(a.op == STAGE && s.v[LAST] == IDS) &&
           !(a.op == ACQUIRE && s.v[ACTIVE] && s.v[TICKET] == TICKETS) &&
           !((a.op == PUBLISH || a.op == CLEAR) && s.v[EPOCH] == EPOCHS);
}
static atto_gen_status model(state *s, action a)
{
    unsigned id = a.id;
    switch (a.op) {
    case STAGE: s->v[G1+s->v[LAST]++] = READY; return ATTO_GEN_OK;
    case STALE_PUBLISH: case STALE_CLEAR: return ATTO_GEN_STALE;
    case PUBLISH:
        if (gen(*s,id) != READY || id == s->v[ACTIVE]) return ATTO_GEN_INVALID;
        s->v[ACTIVE] = (unsigned char)id; ++s->v[EPOCH]; return ATTO_GEN_OK;
    case CLEAR:
        if (!s->v[ACTIVE]) return ATTO_GEN_INVALID;
        s->v[ACTIVE] = 0; ++s->v[EPOCH]; return ATTO_GEN_OK;
    case ACQUIRE:
        if (!s->v[ACTIVE]) return ATTO_GEN_INVALID;
        s->v[L1+s->v[TICKET]++] = s->v[ACTIVE]; return ATTO_GEN_OK;
    case RELEASE:
        if (!id) return ATTO_GEN_INVALID;
        if (!s->v[L1+id-1]) return ATTO_GEN_STALE;
        s->v[L1+id-1] = 0; return ATTO_GEN_OK;
    case RETIRE:
        if (gen(*s,id) != READY) return ATTO_GEN_INVALID;
        if (id == s->v[ACTIVE]) return ATTO_GEN_BUSY;
        s->v[G1+id-1] = RETIRED; return ATTO_GEN_OK;
    case COLLECT:
        if (gen(*s,id) != RETIRED) return ATTO_GEN_INVALID;
        if (pinned(*s,id)) return ATTO_GEN_BUSY;
        s->v[G1+id-1] = 0; return ATTO_GEN_OK;
    default: abort();
    }
}
static void step(atto_generation_registry *r, state *s, action a, unsigned n)
{
    state before = *s;
    atto_gen_status want = model(s,a), got = ATTO_GEN_INVALID;
    uint64_t out = UINT64_MAX, epoch = UINT64_MAX;
    atto_gen_lease lease = {NULL, UINT64_MAX};
    switch (a.op) {
    case STAGE: got = atto_gen_stage(r,&out); CHECK(out == s->v[LAST]); break;
    case PUBLISH: case STALE_PUBLISH:
        got = atto_gen_publish(r,a.id,before.v[EPOCH]+(a.op==STALE_PUBLISH)); break;
    case CLEAR: case STALE_CLEAR:
        got = atto_gen_clear(r,before.v[EPOCH]+(a.op==STALE_CLEAR)); break;
    case ACQUIRE:
        got = atto_gen_acquire(r,&lease,&out);
        if (want == ATTO_GEN_OK) CHECK(out == s->v[ACTIVE] && lease.owner == r && lease.ticket == s->v[TICKET]);
        else CHECK(out == UINT64_MAX && !lease.owner && lease.ticket == UINT64_MAX);
        break;
    case RELEASE: got = atto_gen_release(r,(atto_gen_lease){r,a.id}); break;
    case RETIRE: got = atto_gen_retire(r,a.id); break;
    case COLLECT: got = atto_gen_collect(r,a.id); break;
    default: abort();
    }
    CHECK(got == want);
    CHECK(atto_gen_current(r,&out,&epoch) == ATTO_GEN_OK);
    CHECK(out == s->v[ACTIVE] && epoch == s->v[EPOCH]);
    CHECK(!s->v[ACTIVE] || gen(*s,s->v[ACTIVE]) == READY);
    for (unsigned t=1;t<=TICKETS;++t) {
        unsigned g=s->v[L1+t-1];
        CHECK(!g || (g<=s->v[LAST] && gen(*s,g)!=0));
    }
    if (want != ATTO_GEN_OK) CHECK(!memcmp(s,&before,sizeof before));
}
static void replay(atto_generation_registry *r, state *s, unsigned n)
{
    if (!n) return;
    replay(r,s,nodes[n].parent);
    step(r,s,nodes[n].via,n);
}
static void cleanup(atto_generation_registry *r, state s, unsigned n, action a)
{
    for (unsigned t=1;t<=TICKETS;++t)
        if (s.v[L1+t-1]) CHECK(atto_gen_release(r,(atto_gen_lease){r,t})==ATTO_GEN_OK);
    if (s.v[ACTIVE]) CHECK(atto_gen_clear(r,s.v[EPOCH])==ATTO_GEN_OK);
    for (unsigned g=1;g<=IDS;++g) {
        if (gen(s,g)==READY) CHECK(atto_gen_retire(r,g)==ATTO_GEN_OK);
        if (gen(s,g)) CHECK(atto_gen_collect(r,g)==ATTO_GEN_OK);
    }
    CHECK(atto_gen_destroy(r)==ATTO_GEN_OK);
}
int main(void)
{
    for (unsigned n=0;n<count;++n) {
        for (unsigned op=0;op<OPS;++op) {
            unsigned end=(op==PUBLISH||op==STALE_PUBLISH||op==RETIRE||op==COLLECT||op==RELEASE)?IDS:0;
            for (unsigned id=0;id<=end;++id) {
                action a={op,id}; state s={{0}};
                if (!bounded(nodes[n].s,a)) continue;
                atto_generation_registry *r=atto_gen_create(); CHECK(r);
                replay(r,&s,n); CHECK(!memcmp(&s,&nodes[n].s,sizeof s));
                step(r,&s,a,n); ++checked;
                unsigned k=0; while (k<count && memcmp(&nodes[k].s,&s,sizeof s)) ++k;
                if (k==count) { CHECK(count<MAX_NODES); nodes[count++]=(node){s,n,a}; }
                cleanup(r,s,n,a);
            }
        }
    }
    printf("bounded generation graph: %u reachable states, %u checked transitions\n",count,checked);
    return EXIT_SUCCESS;
}
