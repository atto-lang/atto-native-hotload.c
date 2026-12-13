#include "atto_frame_pool.h"
#include <dlfcn.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
typedef int64_t (*guest_fn)(int64_t *, atomic_int *, atomic_int *);
typedef struct { void *handle; guest_fn call; atto_image_descriptor_v1 desc; } image;
static unsigned disposed;
static image *load(const char *path)
{
    image *i = calloc(1, sizeof *i); CHECK(i);
    i->handle = dlopen(path, RTLD_NOW | RTLD_LOCAL); CHECK(i->handle);
    (void)dlerror(); void *sym = dlsym(i->handle,"atto_test_checked_step");
    CHECK(!dlerror() && sym && sizeof sym == sizeof i->call);
    memcpy(&i->call, &sym, sizeof i->call);
    (void)dlerror(); sym = dlsym(i->handle,"atto_test_descriptor");
    CHECK(!dlerror() && sym); memcpy(&i->desc, sym, sizeof i->desc);
    return i;
}
static int unload(void *resource)
{
    image *i = resource;
    CHECK(dlclose(i->handle) == 0); ++disposed; free(i); return 0;
}
typedef struct {
    atto_frame_pool *p; atto_frame_handle h; atto_frame_token token;
    atomic_int entered, proceed; int64_t state; int delta, expect_cancel;
    atto_step_outcome outcome; atto_pool_step_result result; atto_gen_status status;
} invocation;
static atto_step_outcome invoke(void *resource, void *context)
{
    image *i = resource; invocation *j = context;
    CHECK(i->call(&j->state,&j->entered,&j->proceed) == j->delta);
    int requested = 0;
    CHECK(atto_pool_cancel_requested(j->p,j->h,j->token,&requested) == ATTO_GEN_OK);
    CHECK(requested == j->expect_cancel);
    return j->outcome;
}
static void *run(void *context)
{
    invocation *j = context;
    j->status = atto_pool_step_owned(j->p,j->h,j->token,invoke,j,&j->result);
    return NULL;
}
int main(int argc, char **argv)
{
    CHECK(argc == 4);
    image *first = load(argv[1]);
    atto_frame_pool *p = atto_pool_create_checked_v1(&first->desc); CHECK(p);
    atto_frame_handle a,b; CHECK(atto_pool_open(p,&a)==ATTO_GEN_OK && atto_pool_open(p,&b)==ATTO_GEN_OK);
    uint64_t old,next,epoch=0;
    CHECK(atto_pool_stage_checked_owned_v1(p,first,unload,&first->desc,&old)==ATTO_GEN_OK);
    CHECK(atto_pool_publish(p,old,epoch++)==ATTO_GEN_OK);
    for (unsigned n=0;n<128;++n) {
        int delta=n%2?10:1, nd=n%2?1:10;
        atto_frame_state x,y; CHECK(atto_pool_begin(p,a,&x)==ATTO_GEN_OK && x.generation==old);
        invocation j={.p=p,.h=a,.token=x.token,.delta=delta,.expect_cancel=1,.outcome=ATTO_STEP_SUSPEND};
        atomic_init(&j.entered,0); atomic_init(&j.proceed,0);
        pthread_t t; CHECK(!pthread_create(&t,NULL,run,&j));
        while(!atomic_load(&j.entered)) sched_yield();
        image *bad=load(argv[3]); uint64_t sentinel=999, current, observed_epoch;
        CHECK(atto_pool_stage_checked_owned_v1(p,bad,unload,&bad->desc,&sentinel)==ATTO_GEN_INVALID && sentinel==999);
        CHECK(atto_pool_current(p,&current,&observed_epoch)==ATTO_GEN_OK && current==old && observed_epoch==epoch);
        CHECK(unload(bad)==0); /* ownership did not transfer */
        CHECK(atto_pool_request_cancel(p,a,x.token)==ATTO_GEN_OK);
        image *candidate=load(argv[1+(n%2==0)]);
        CHECK(atto_pool_stage_checked_owned_v1(p,candidate,unload,&candidate->desc,&next)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(p,next,epoch++)==ATTO_GEN_OK);
        CHECK(atto_pool_retire(p,old)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY && disposed==2*n+1);
        CHECK(atto_pool_cancel_complete(p,a,x.token)==ATTO_GEN_BUSY);
        CHECK(atto_pool_begin(p,b,&y)==ATTO_GEN_OK && y.generation==next);
        invocation k={.p=p,.h=b,.token=y.token,.delta=nd,.outcome=ATTO_STEP_FINISH};
        atomic_init(&k.entered,0); atomic_init(&k.proceed,1);
        CHECK(atto_pool_step_owned(p,b,y.token,invoke,&k,&k.result)==ATTO_GEN_OK && k.state==nd);
        atomic_store(&j.proceed,1); CHECK(!pthread_join(t,NULL));
        CHECK(j.status==ATTO_GEN_OK && j.state==delta && j.result.outcome==ATTO_STEP_SUSPEND);
        CHECK(j.result.suspended.generation==old && atto_pool_collect(p,old)==ATTO_GEN_BUSY);
        CHECK(atto_pool_resume(p,a,x.token,&x)==ATTO_GEN_STALE);
        x=j.result.suspended; CHECK(atto_pool_resume(p,a,x.token,&x)==ATTO_GEN_OK && x.generation==old);
        j.token=x.token; j.state=0; j.outcome=ATTO_STEP_ABORT_CLEANED;
        CHECK(atto_pool_step_owned(p,a,x.token,invoke,&j,&j.result)==ATTO_GEN_OK && j.state==delta);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_OK && disposed==2*n+2);
        old=next;
    }
    CHECK(atto_pool_close(p,a)==ATTO_GEN_OK && atto_pool_close(p,b)==ATTO_GEN_OK);
    CHECK(atto_pool_clear(p,epoch)==ATTO_GEN_OK && atto_pool_retire(p,old)==ATTO_GEN_OK);
    CHECK(atto_pool_collect(p,old)==ATTO_GEN_OK && disposed==257);
    CHECK(atto_pool_destroy(p)==ATTO_GEN_OK);
    puts("128 checked DSO cutovers, 384 native calls, 128 incompatible refusals, 257 closes passed");
    return EXIT_SUCCESS;
}
