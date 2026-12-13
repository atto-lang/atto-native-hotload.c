#include "atto_frame_pool.h"
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)

typedef struct {
    atto_frame_pool *p;
    atto_frame_handle h;
    atto_frame_token token;
    atomic_int entered, observed, proceed;
    atto_gen_status status;
} invocation;
static int release(void *resource)
{
    ++*(unsigned *)resource;
    return 0;
}
static void visitor(void *resource, void *context)
{
    invocation *j=context;
    CHECK(*(unsigned *)resource==0);
    atomic_store(&j->entered,1);
    int requested=0;
    while (!requested) {
        CHECK(atto_pool_cancel_requested(j->p,j->h,j->token,&requested)==ATTO_GEN_OK);
        if (!requested) sched_yield();
    }
    atomic_store(&j->observed,1);
    while (!atomic_load(&j->proceed)) sched_yield();
    CHECK(*(unsigned *)resource==0);
}
static void *run(void *context)
{
    invocation *j=context;
    j->status=atto_pool_visit_owned(j->p,j->h,j->token,visitor,j);
    return NULL;
}
int main(void)
{
    for (unsigned n=0;n<64;++n) {
        atto_frame_pool *p=atto_pool_create(); CHECK(p);
        unsigned disposed=0; uint64_t old,next;
        CHECK(atto_pool_stage_owned(p,&disposed,release,&old)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(p,old,0)==ATTO_GEN_OK);
        atto_frame_handle h; atto_frame_state f;
        CHECK(atto_pool_open(p,&h)==ATTO_GEN_OK);
        CHECK(atto_pool_begin(p,h,&f)==ATTO_GEN_OK);
        atto_frame_token stale=f.token;
        CHECK(atto_pool_suspend(p,h,f.token,&f)==ATTO_GEN_OK);
        CHECK(atto_pool_resume(p,h,f.token,&f)==ATTO_GEN_OK);
        int requested=99;
        CHECK(atto_pool_request_cancel(p,h,stale)==ATTO_GEN_STALE);
        CHECK(atto_pool_cancel_requested(p,h,stale,&requested)==ATTO_GEN_STALE && requested==99);
        CHECK(atto_pool_cancel_requested(p,h,f.token,&requested)==ATTO_GEN_OK && !requested);
        invocation j={.p=p,.h=h,.token=f.token};
        atomic_init(&j.entered,0); atomic_init(&j.observed,0); atomic_init(&j.proceed,0);
        pthread_t t; CHECK(!pthread_create(&t,NULL,run,&j));
        while (!atomic_load(&j.entered)) sched_yield();
        CHECK(atto_pool_request_cancel(p,h,stale)==ATTO_GEN_STALE);
        CHECK(atto_pool_request_cancel(p,h,f.token)==ATTO_GEN_OK);
        CHECK(atto_pool_request_cancel(p,h,f.token)==ATTO_GEN_OK);
        while (!atomic_load(&j.observed)) sched_yield();
        CHECK(atto_pool_stage(p,&next)==ATTO_GEN_OK && atto_pool_publish(p,next,1)==ATTO_GEN_OK);
        CHECK(atto_pool_retire(p,old)==ATTO_GEN_OK);
        CHECK(atto_pool_cancel_complete(p,h,f.token)==ATTO_GEN_BUSY);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY && !disposed);
        atomic_store(&j.proceed,1); CHECK(!pthread_join(t,NULL));
        CHECK(j.status==ATTO_GEN_OK);
        CHECK(atto_pool_suspend(p,h,f.token,&f)==ATTO_GEN_OK);
        CHECK(atto_pool_cancel_requested(p,h,f.token,&requested)==ATTO_GEN_OK && requested==1);
        CHECK(atto_pool_resume(p,h,f.token,&f)==ATTO_GEN_OK);
        CHECK(atto_pool_cancel_requested(p,h,f.token,&requested)==ATTO_GEN_OK && requested==1);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY);
        stale=f.token;
        CHECK((n%2?atto_pool_finish(p,h,f.token):atto_pool_cancel_complete(p,h,f.token))==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_OK && disposed==1);
        CHECK(atto_pool_begin(p,h,&f)==ATTO_GEN_OK && f.generation==next);
        CHECK(atto_pool_request_cancel(p,h,stale)==ATTO_GEN_STALE);
        CHECK(atto_pool_cancel_requested(p,h,f.token,&requested)==ATTO_GEN_OK && !requested);
        CHECK(atto_pool_finish(p,h,f.token)==ATTO_GEN_OK && atto_pool_close(p,h)==ATTO_GEN_OK);
        CHECK(atto_pool_clear(p,2)==ATTO_GEN_OK && atto_pool_retire(p,next)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,next)==ATTO_GEN_OK && atto_pool_destroy(p)==ATTO_GEN_OK);
    }
    puts("pool cancellation: 64 cooperative request/execution/retirement cycles PASS");
    return EXIT_SUCCESS;
}
