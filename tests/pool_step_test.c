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
    atomic_int entered, proceed;
    atto_step_outcome outcome;
    atto_pool_step_result result;
    atto_gen_status status;
    unsigned calls;
} invocation;
static int release(void *resource) { ++*(unsigned *)resource; return 0; }
static atto_step_outcome step(void *resource, void *context)
{
    invocation *j=context;
    ++j->calls;
    CHECK(*(unsigned *)resource==0);
    atomic_store(&j->entered,1);
    while (!atomic_load(&j->proceed)) sched_yield();
    int requested=0;
    CHECK(atto_pool_cancel_requested(j->p,j->h,j->token,&requested)==ATTO_GEN_OK && requested);
    CHECK(*(unsigned *)resource==0);
    return j->outcome;
}
static void *run(void *context)
{
    invocation *j=context;
    j->status=atto_pool_step_owned(j->p,j->h,j->token,step,j,&j->result);
    return NULL;
}
int main(void)
{
    for (unsigned n=0;n<128;++n) {
        atto_frame_pool *p=atto_pool_create(); CHECK(p);
        unsigned disposed=0; uint64_t old,next;
        CHECK(atto_pool_stage_owned(p,&disposed,release,&old)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(p,old,0)==ATTO_GEN_OK);
        atto_frame_handle h; atto_frame_state f,unused;
        CHECK(atto_pool_open(p,&h)==ATTO_GEN_OK);
        CHECK(atto_pool_begin(p,h,&f)==ATTO_GEN_OK);
        atto_step_outcome outcome=(atto_step_outcome)(n%5);
        invocation j={.p=p,.h=h,.token=f.token,.outcome=outcome,.result={.outcome=ATTO_STEP_FINISH,.suspended={.generation=999}}};
        atomic_init(&j.entered,0); atomic_init(&j.proceed,0);
        pthread_t t; CHECK(!pthread_create(&t,NULL,run,&j));
        while (!atomic_load(&j.entered)) sched_yield();
        CHECK(atto_pool_step_owned(p,h,f.token,step,&j,&j.result)==ATTO_GEN_BUSY);
        CHECK(atto_pool_suspend(p,h,f.token,&unused)==ATTO_GEN_BUSY);
        CHECK(atto_pool_finish(p,h,f.token)==ATTO_GEN_BUSY);
        CHECK(atto_pool_cancel_complete(p,h,f.token)==ATTO_GEN_BUSY);
        CHECK(atto_pool_close(p,h)==ATTO_GEN_BUSY);
        CHECK(atto_pool_request_cancel(p,h,f.token)==ATTO_GEN_OK);
        CHECK(atto_pool_stage(p,&next)==ATTO_GEN_OK && atto_pool_publish(p,next,1)==ATTO_GEN_OK);
        CHECK(atto_pool_retire(p,old)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY && !disposed);
        atomic_store(&j.proceed,1); CHECK(!pthread_join(t,NULL));
        CHECK(j.calls==1);
        if (outcome==ATTO_STEP_SUSPEND) {
            CHECK(j.status==ATTO_GEN_OK && j.result.outcome==outcome);
            CHECK(j.result.suspended.generation==old);
            CHECK(atto_pool_cancel_complete(p,h,f.token)==ATTO_GEN_STALE);
            CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY);
            f=j.result.suspended;
            int requested=0;
            CHECK(atto_pool_cancel_requested(p,h,f.token,&requested)==ATTO_GEN_OK && requested);
            CHECK(atto_pool_step_owned(p,h,f.token,step,&j,&j.result)==ATTO_GEN_INVALID);
            CHECK(atto_pool_resume(p,h,f.token,&f)==ATTO_GEN_OK && f.generation==old);
            j.token=f.token; j.outcome=ATTO_STEP_ABORT_CLEANED;
            CHECK(atto_pool_step_owned(p,h,f.token,step,&j,&j.result)==ATTO_GEN_OK);
            CHECK(j.calls==2 && j.result.outcome==ATTO_STEP_ABORT_CLEANED);
        } else if (outcome==ATTO_STEP_RETAIN || (unsigned)outcome==4) {
            CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY);
            if (outcome==ATTO_STEP_RETAIN) {
                CHECK(j.status==ATTO_GEN_OK && j.result.outcome==outcome && j.result.suspended.generation==0);
            } else {
                CHECK(j.status==ATTO_GEN_INVALID && j.result.outcome==ATTO_STEP_FINISH && j.result.suspended.generation==999);
            }
            CHECK(atto_pool_cancel_complete(p,h,f.token)==ATTO_GEN_OK);
        } else {
            CHECK(j.status==ATTO_GEN_OK && j.result.outcome==outcome && j.result.suspended.generation==0);
            CHECK(atto_pool_finish(p,h,f.token)==ATTO_GEN_STALE);
        }
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_OK && disposed==1);
        CHECK(atto_pool_begin(p,h,&f)==ATTO_GEN_OK && f.generation==next);
        CHECK(atto_pool_step_owned(p,h,j.token,step,&j,&j.result)==ATTO_GEN_STALE);
        CHECK(atto_pool_finish(p,h,f.token)==ATTO_GEN_OK && atto_pool_close(p,h)==ATTO_GEN_OK);
        CHECK(atto_pool_clear(p,2)==ATTO_GEN_OK && atto_pool_retire(p,next)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,next)==ATTO_GEN_OK && atto_pool_destroy(p)==ATTO_GEN_OK);
    }
    puts("pool step: 128 concurrent outcome settlement cycles PASS");
    return EXIT_SUCCESS;
}
