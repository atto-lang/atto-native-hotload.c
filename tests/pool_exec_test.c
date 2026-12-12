#include "atto_frame_pool.h"
#include <dlfcn.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
typedef int64_t (*step_fn)(int64_t *,atomic_int *,atomic_int *);
typedef struct { void *handle; step_fn step; int delta; } image;
static unsigned disposed;
static image *load(const char *path,int delta)
{
    image *i=calloc(1,sizeof *i); CHECK(i);
    i->handle=dlopen(path,RTLD_NOW|RTLD_LOCAL); CHECK(i->handle);
    (void)dlerror(); void *sym=dlsym(i->handle,"atto_test_gated_step");
    CHECK(!dlerror() && sym && sizeof sym==sizeof i->step);
    memcpy(&i->step,&sym,sizeof i->step); i->delta=delta; return i;
}
static int unload(void *resource)
{
    image *i=resource; CHECK(dlclose(i->handle)==0); ++disposed; free(i); return 0;
}
typedef struct {
    atto_frame_pool *pool; atto_frame_handle h; atto_frame_token token;
    atomic_int entered,proceed; int64_t state; int delta; atto_gen_status status;
} invocation;
static void invoke(void *resource,void *context)
{
    image *i=resource; invocation *j=context;
    CHECK(i->delta==j->delta);
    CHECK(i->step(&j->state,&j->entered,&j->proceed)==j->delta);
}
static void *run(void *context)
{
    invocation *j=context;
    j->status=atto_pool_visit_owned(j->pool,j->h,j->token,invoke,j);
    return NULL;
}
int main(int argc,char **argv)
{
    CHECK(argc==3); atto_frame_pool *p=atto_pool_create(); CHECK(p);
    atto_frame_handle a,b; CHECK(atto_pool_open(p,&a)==ATTO_GEN_OK && atto_pool_open(p,&b)==ATTO_GEN_OK);
    uint64_t old,next,epoch=0; CHECK(atto_pool_stage_owned(p,load(argv[1],1),unload,&old)==ATTO_GEN_OK);
    CHECK(atto_pool_publish(p,old,epoch++)==ATTO_GEN_OK);
    for(unsigned n=0;n<256;++n) {
        int delta=n%2?10:1, nd=n%2?1:10;
        atto_frame_state x,y,out; CHECK(atto_pool_begin(p,a,&x)==ATTO_GEN_OK && x.generation==old);
        invocation j={.pool=p,.h=a,.token=x.token,.delta=delta};
        atomic_init(&j.entered,0); atomic_init(&j.proceed,0);
        pthread_t t; CHECK(!pthread_create(&t,NULL,run,&j));
        while(!atomic_load(&j.entered)) sched_yield();
        /* The worker is now inside the old DSO, waiting for main. All of
         * these calls must complete before releasing it (CTest timeout). */
        CHECK(atto_pool_stage_owned(p,load(argv[1+(n%2==0)],nd),unload,&next)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(p,next,epoch++)==ATTO_GEN_OK);
        CHECK(atto_pool_retire(p,old)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY && disposed==n);
        CHECK(atto_pool_finish(p,a,x.token)==ATTO_GEN_BUSY);
        CHECK(atto_pool_cancel_complete(p,a,x.token)==ATTO_GEN_BUSY);
        CHECK(atto_pool_suspend(p,a,x.token,&out)==ATTO_GEN_BUSY);
        CHECK(atto_pool_close(p,a)==ATTO_GEN_BUSY);
        CHECK(atto_pool_visit_owned(p,a,x.token,invoke,&j)==ATTO_GEN_BUSY);
        CHECK(atto_pool_begin(p,b,&y)==ATTO_GEN_OK && y.generation==next);
        invocation k={.pool=p,.h=b,.token=y.token,.delta=nd};
        atomic_init(&k.entered,0); atomic_init(&k.proceed,1);
        CHECK(atto_pool_visit_owned(p,b,y.token,invoke,&k)==ATTO_GEN_OK && k.state==nd);
        CHECK(atto_pool_finish(p,b,y.token)==ATTO_GEN_OK);
        atomic_store(&j.proceed,1); CHECK(!pthread_join(t,NULL));
        CHECK(j.status==ATTO_GEN_OK && j.state==delta);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_BUSY);
        CHECK(atto_pool_suspend(p,a,x.token,&x)==ATTO_GEN_OK);
        CHECK(atto_pool_visit_owned(p,a,j.token,invoke,&j)==ATTO_GEN_STALE);
        CHECK(atto_pool_visit_owned(p,a,x.token,invoke,&j)==ATTO_GEN_INVALID);
        CHECK(atto_pool_resume(p,a,x.token,&x)==ATTO_GEN_OK);
        j.state=0; CHECK(atto_pool_visit_owned(p,a,x.token,invoke,&j)==ATTO_GEN_OK && j.state==delta);
        CHECK((n%2?atto_pool_cancel_complete(p,a,x.token):atto_pool_finish(p,a,x.token))==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,old)==ATTO_GEN_OK && disposed==n+1);
        old=next;
    }
    CHECK(atto_pool_close(p,a)==ATTO_GEN_OK && atto_pool_close(p,b)==ATTO_GEN_OK);
    CHECK(atto_pool_clear(p,epoch)==ATTO_GEN_OK && atto_pool_retire(p,old)==ATTO_GEN_OK);
    CHECK(atto_pool_collect(p,old)==ATTO_GEN_OK && disposed==257);
    CHECK(atto_pool_destroy(p)==ATTO_GEN_OK);
    puts("pool execution: 256 overlapping image cutovers, 768 native calls, 257 disposals PASS");
    return EXIT_SUCCESS;
}
