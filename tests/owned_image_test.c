#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
typedef int64_t (*step_fn)(int64_t *);
typedef struct { void *handle; step_fn step; int64_t delta; int close_failed; } image;
static unsigned opened, closed, attempts;
static int dispose(void *resource)
{
    image *i=resource;
    ++attempts;
    if (i->close_failed) return 1;
    if (dlclose(i->handle)!=0) { i->close_failed=1; return 1; }
    ++closed; free(i); return 0;
}
static image *open_image(const char *path,int64_t delta)
{
    image *i=calloc(1,sizeof *i); CHECK(i);
    i->handle=dlopen(path,RTLD_NOW|RTLD_LOCAL); CHECK(i->handle);
    (void)dlerror(); void *sym=dlsym(i->handle,"atto_test_step");
    CHECK(!dlerror() && sym && sizeof sym==sizeof i->step);
    memcpy(&i->step,&sym,sizeof i->step); i->delta=delta; ++opened; return i;
}
static void call(atto_generation_registry *r,atto_gen_lease lease,int64_t *state,int64_t *expected,int64_t delta)
{
    void *resource=NULL; CHECK(atto_gen_owned_resource(r,lease,&resource)==ATTO_GEN_OK);
    image *i=resource; CHECK(i->delta==delta); *expected+=delta;
    CHECK(i->step(state)==*expected && *state==*expected);
}
static unsigned mock_calls;
static int fail_once(void *p) { CHECK(p); return ++mock_calls==1; }
int main(int argc,char **argv)
{
    CHECK(argc==3);
    atto_generation_registry *r=atto_gen_create(),*alien=atto_gen_create(); CHECK(r && alien);
    uint64_t old,next,g,epoch=0,untouched=UINT64_MAX;
    int64_t state=0,expected=0; int marker=0; void *out=&marker;
    image *initial=open_image(argv[1],1);
    CHECK(atto_gen_stage_owned(r,initial,dispose,&old)==ATTO_GEN_OK);
    CHECK(atto_gen_stage_owned(r,initial,dispose,&untouched)==ATTO_GEN_INVALID && untouched==UINT64_MAX);
    CHECK(atto_gen_publish(r,old,epoch++)==ATTO_GEN_OK);
    for(unsigned n=0;n<1000;++n) {
        int64_t d=n%2?10:1, nd=n%2?1:10;
        atto_gen_lease a,b; CHECK(atto_gen_acquire(r,&a,&g)==ATTO_GEN_OK && g==old);
        call(r,a,&state,&expected,d);
        CHECK(atto_gen_stage_owned(r,open_image(argv[1+(n%2==0)],nd),dispose,&next)==ATTO_GEN_OK);
        CHECK(atto_gen_publish(r,next,epoch++)==ATTO_GEN_OK && atto_gen_retire(r,old)==ATTO_GEN_OK);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_BUSY && closed==n && attempts==n);
        CHECK(atto_gen_acquire(r,&b,&g)==ATTO_GEN_OK && g==next);
        call(r,b,&state,&expected,nd); call(r,a,&state,&expected,d);
        CHECK(atto_gen_owned_resource(alien,a,&out)==ATTO_GEN_INVALID && out==&marker);
        CHECK(atto_gen_release(r,a)==ATTO_GEN_OK);
        CHECK(atto_gen_owned_resource(r,a,&out)==ATTO_GEN_STALE && out==&marker);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_OK && closed==n+1 && attempts==n+1);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_INVALID && attempts==n+1);
        CHECK(atto_gen_release(r,b)==ATTO_GEN_OK); old=next;
    }
    CHECK(state==16500 && expected==16500);
    CHECK(atto_gen_clear(r,epoch++)==ATTO_GEN_OK && atto_gen_retire(r,old)==ATTO_GEN_OK);
    CHECK(atto_gen_collect(r,old)==ATTO_GEN_OK && opened==1001 && closed==1001 && attempts==1001);
    /* Retry-safe disposer failure preserves slot ownership; no resurrection. */
    CHECK(atto_gen_stage_owned(r,&marker,fail_once,&g)==ATTO_GEN_OK);
    CHECK(atto_gen_retire(r,g)==ATTO_GEN_OK);
    CHECK(atto_gen_collect(r,g)==ATTO_GEN_DISPOSE_FAILED && mock_calls==1);
    CHECK(atto_gen_destroy(r)==ATTO_GEN_BUSY);
    CHECK(atto_gen_publish(r,g,epoch)==ATTO_GEN_INVALID);
    CHECK(atto_gen_stage_owned(r,&marker,fail_once,&untouched)==ATTO_GEN_INVALID && untouched==UINT64_MAX);
    CHECK(atto_gen_collect(r,g)==ATTO_GEN_OK && mock_calls==2);
    CHECK(atto_gen_collect(r,g)==ATTO_GEN_INVALID && mock_calls==2);
    /* failed staging at capacity never disposes or changes output */
    uint64_t ids[8]; for(unsigned i=0;i<8;++i)CHECK(atto_gen_stage(r,&ids[i])==ATTO_GEN_OK);
    CHECK(atto_gen_stage_owned(r,&marker,fail_once,&untouched)==ATTO_GEN_LIMIT && untouched==UINT64_MAX && mock_calls==2);
    for(unsigned i=0;i<8;++i)CHECK(atto_gen_retire(r,ids[i])==ATTO_GEN_OK && atto_gen_collect(r,ids[i])==ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r)==ATTO_GEN_OK && atto_gen_destroy(alien)==ATTO_GEN_OK);
    puts("owned images: 1000 cutovers, 3000 calls, 1001 successful disposals, retry/capacity/stale checks PASS");
    return EXIT_SUCCESS;
}
