#include "atto_frame_pool.h"
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
typedef HANDLE thread;
#define THREAD_RET DWORD WINAPI
#define THREAD_DONE 0
#else
#include <pthread.h>
typedef pthread_t thread;
#define THREAD_RET void *
#define THREAD_DONE NULL
#endif
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
enum { BEGIN, CLOSE, RESUME, CANCEL, PUBLISH };
typedef struct {
    atto_frame_pool *pool; atto_frame_handle h; atto_frame_token token;
    int op; uint64_t id,epoch; atto_gen_status status; atto_frame_state out;
} job;
static THREAD_RET worker(void *arg)
{
    job *j=arg;
    switch(j->op) {
    case BEGIN: j->status=atto_pool_begin(j->pool,j->h,&j->out); break;
    case CLOSE: j->status=atto_pool_close(j->pool,j->h); break;
    case RESUME: j->status=atto_pool_resume(j->pool,j->h,j->token,&j->out); break;
    case CANCEL: j->status=atto_pool_cancel_complete(j->pool,j->h,j->token); break;
    case PUBLISH: j->status=atto_pool_publish(j->pool,j->id,j->epoch); break;
    default: abort();
    }
    return THREAD_DONE;
}
static void pair(job *a,job *b)
{
    thread x,y;
#ifdef _WIN32
    x=CreateThread(NULL,0,worker,a,0,NULL); y=CreateThread(NULL,0,worker,b,0,NULL);
    CHECK(x && y); CHECK(WaitForSingleObject(x,INFINITE)==WAIT_OBJECT_0); CHECK(WaitForSingleObject(y,INFINITE)==WAIT_OBJECT_0);
    CHECK(CloseHandle(x)); CHECK(CloseHandle(y));
#else
    CHECK(!pthread_create(&x,NULL,worker,a)); CHECK(!pthread_create(&y,NULL,worker,b));
    CHECK(!pthread_join(x,NULL)); CHECK(!pthread_join(y,NULL));
#endif
}
int main(void)
{
    atto_frame_pool *p=atto_pool_create(), *foreign=atto_pool_create(); CHECK(p && foreign);
    uint64_t old,next,epoch=0; atto_frame_handle h,prior={0},alien;
    atto_frame_state v;
    CHECK(atto_pool_stage(p,&old)==ATTO_GEN_OK && atto_pool_publish(p,old,epoch++)==ATTO_GEN_OK);
    CHECK(atto_pool_open(foreign,&alien)==ATTO_GEN_OK);
    CHECK(atto_pool_begin(p,alien,&v)==ATTO_GEN_INVALID);
    CHECK(atto_pool_close(foreign,alien)==ATTO_GEN_OK && atto_pool_destroy(foreign)==ATTO_GEN_OK);
    for(unsigned i=0;i<512;++i) {
        CHECK(atto_pool_open(p,&h)==ATTO_GEN_OK && h.id>prior.id);
        if(i) CHECK(atto_pool_begin(p,prior,&v)==ATTO_GEN_STALE);
        job a={.pool=p,.h=h,.op=BEGIN}, b={.pool=p,.h=h,.op=CLOSE};
        pair(&a,&b);
        if(a.status==ATTO_GEN_OK) {
            CHECK(b.status==ATTO_GEN_BUSY); CHECK(atto_pool_finish(p,h,a.out.token)==ATTO_GEN_OK);
            CHECK(atto_pool_close(p,h)==ATTO_GEN_OK);
        } else CHECK(a.status==ATTO_GEN_STALE && b.status==ATTO_GEN_OK);
        prior=h;
        CHECK(atto_pool_open(p,&h)==ATTO_GEN_OK && h.id>prior.id);
        CHECK(atto_pool_begin(p,prior,&v)==ATTO_GEN_STALE);
        CHECK(atto_pool_stage(p,&next)==ATTO_GEN_OK);
        a=(job){.pool=p,.h=h,.op=BEGIN}; b=(job){.pool=p,.op=PUBLISH,.id=next,.epoch=epoch++};
        pair(&a,&b); CHECK(a.status==ATTO_GEN_OK && b.status==ATTO_GEN_OK);
        CHECK(a.out.generation==old || a.out.generation==next);
        CHECK(atto_pool_retire(p,old)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,old)==(a.out.generation==old?ATTO_GEN_BUSY:ATTO_GEN_OK));
        int pinned_old=a.out.generation==old;
        CHECK(atto_pool_suspend(p,h,a.out.token,&v)==ATTO_GEN_OK);
        a=(job){.pool=p,.h=h,.token=v.token,.op=RESUME}; b=(job){.pool=p,.h=h,.token=v.token,.op=CANCEL};
        pair(&a,&b);
        if(a.status==ATTO_GEN_OK) {
            CHECK(b.status==ATTO_GEN_STALE && a.out.generation==v.generation);
            CHECK(atto_pool_finish(p,h,a.out.token)==ATTO_GEN_OK);
        } else CHECK(a.status==ATTO_GEN_STALE && b.status==ATTO_GEN_OK);
        if(pinned_old) CHECK(atto_pool_collect(p,old)==ATTO_GEN_OK);
        CHECK(atto_pool_close(p,h)==ATTO_GEN_OK);
        CHECK(atto_pool_resume(p,h,v.token,&v)==ATTO_GEN_STALE);
        prior=h; old=next;
    }
    atto_frame_handle slots[32], sentinel={NULL,UINT64_MAX};
    for(unsigned i=0;i<32;++i)CHECK(atto_pool_open(p,&slots[i])==ATTO_GEN_OK);
    CHECK(atto_pool_open(p,&sentinel)==ATTO_GEN_LIMIT && !sentinel.owner && sentinel.id==UINT64_MAX);
    CHECK(atto_pool_destroy(p)==ATTO_GEN_BUSY);
    for(unsigned i=0;i<32;++i)CHECK(atto_pool_close(p,slots[i])==ATTO_GEN_OK);
    CHECK(atto_pool_clear(p,epoch)==ATTO_GEN_OK && atto_pool_retire(p,old)==ATTO_GEN_OK && atto_pool_collect(p,old)==ATTO_GEN_OK);
    CHECK(atto_pool_destroy(p)==ATTO_GEN_OK);
    puts("synchronized frame pool: 1536 two-thread races, stale handle and capacity checks PASS");
    return EXIT_SUCCESS;
}
