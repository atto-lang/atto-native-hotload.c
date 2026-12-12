#include "atto_frame_pool.h"
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)

typedef struct {
    atto_frame_pool *p;
    uint64_t id;
    atomic_int entered, proceed;
    unsigned calls;
    atto_gen_status status;
} disposal;

static int release(void *resource)
{
    disposal *d = resource;
    ++d->calls;
    uint64_t id, epoch;
    CHECK(atto_pool_current(d->p,&id,&epoch)==ATTO_GEN_OK);
    CHECK(atto_pool_collect(d->p,d->id)==ATTO_GEN_BUSY);
    if (d->calls==1) {
        atomic_store(&d->entered,1);
        while (!atomic_load(&d->proceed)) sched_yield();
        return 1; /* failure preserves ownership for retry */
    }
    return 0;
}
static void *collect(void *context)
{
    disposal *d = context;
    d->status = atto_pool_collect(d->p,d->id);
    return NULL;
}
int main(void)
{
    for (unsigned n=0;n<64;++n) {
        atto_frame_pool *p=atto_pool_create(); CHECK(p);
        disposal d={.p=p};
        atomic_init(&d.entered,0); atomic_init(&d.proceed,0);
        CHECK(atto_pool_stage_owned(p,&d,release,&d.id)==ATTO_GEN_OK);
        CHECK(atto_pool_retire(p,d.id)==ATTO_GEN_OK);
        pthread_t t; CHECK(!pthread_create(&t,NULL,collect,&d));
        while (!atomic_load(&d.entered)) sched_yield();
        uint64_t next, duplicate=0, extra[6];
        CHECK(atto_pool_destroy(p)==ATTO_GEN_BUSY);
        CHECK(atto_pool_collect(p,d.id)==ATTO_GEN_BUSY);
        CHECK(atto_pool_stage_owned(p,&d,release,&duplicate)==ATTO_GEN_INVALID && duplicate==0);
        CHECK(atto_pool_publish(p,d.id,0)==ATTO_GEN_INVALID);
        CHECK(atto_pool_stage(p,&next)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(p,next,0)==ATTO_GEN_OK);
        for (unsigned i=0;i<6;++i) CHECK(atto_pool_stage(p,&extra[i])==ATTO_GEN_OK);
        CHECK(atto_pool_stage(p,&duplicate)==ATTO_GEN_LIMIT);
        atto_frame_handle h; atto_frame_state f;
        CHECK(atto_pool_open(p,&h)==ATTO_GEN_OK);
        CHECK(atto_pool_begin(p,h,&f)==ATTO_GEN_OK && f.generation==next);
        CHECK(atto_pool_finish(p,h,f.token)==ATTO_GEN_OK);
        CHECK(atto_pool_close(p,h)==ATTO_GEN_OK);
        atomic_store(&d.proceed,1); CHECK(!pthread_join(t,NULL));
        CHECK(d.status==ATTO_GEN_DISPOSE_FAILED && d.calls==1);
        CHECK(atto_pool_stage_owned(p,&d,release,&duplicate)==ATTO_GEN_INVALID);
        CHECK(atto_pool_collect(p,d.id)==ATTO_GEN_OK && d.calls==2);
        CHECK(atto_pool_collect(p,d.id)==ATTO_GEN_INVALID);
        CHECK(atto_pool_stage(p,&duplicate)==ATTO_GEN_OK && duplicate!=d.id);
        CHECK(atto_pool_retire(p,duplicate)==ATTO_GEN_OK && atto_pool_collect(p,duplicate)==ATTO_GEN_OK);
        CHECK(atto_pool_clear(p,1)==ATTO_GEN_OK);
        CHECK(atto_pool_retire(p,next)==ATTO_GEN_OK && atto_pool_collect(p,next)==ATTO_GEN_OK);
        for (unsigned i=0;i<6;++i) CHECK(atto_pool_retire(p,extra[i])==ATTO_GEN_OK && atto_pool_collect(p,extra[i])==ATTO_GEN_OK);
        CHECK(atto_pool_destroy(p)==ATTO_GEN_OK);
    }
    puts("pool disposal: 64 overlapping failure/retry cycles PASS");
    return EXIT_SUCCESS;
}
