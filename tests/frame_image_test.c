#include "atto_frame.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
typedef int64_t (*step_fn)(int64_t *);
typedef struct { void *handle; step_fn step; uint64_t id; int64_t delta; } image;
static image open_image(const char *path, int64_t delta)
{
    image i = {0};
    i.handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!i.handle) { fprintf(stderr,"dlopen: %s\n",dlerror()); exit(EXIT_FAILURE); }
    (void)dlerror();
    void *symbol = dlsym(i.handle,"atto_test_step");
    CHECK(!dlerror() && symbol && sizeof symbol == sizeof i.step);
    memcpy(&i.step,&symbol,sizeof i.step);
    i.delta = delta;
    return i;
}
static void call(image *i, atto_frame_state frame, int64_t *state, int64_t *expected)
{
    CHECK(i->handle && i->step && frame.generation == i->id);
    *expected += i->delta;
    CHECK(i->step(state) == *expected && *state == *expected);
}
static void collect(atto_generation_registry *r, image *i)
{
    /* Harness, not production ownership: never close until ledger admits it. */
    CHECK(atto_gen_collect(r,i->id)==ATTO_GEN_OK);
    CHECK(dlclose(i->handle)==0);
    *i=(image){0};
}
int main(int argc, char **argv)
{
    CHECK(argc==3 && strcmp(argv[1],argv[2])!=0);
    atto_generation_registry *r=atto_gen_create(); CHECK(r);
    atto_frame *old_frame=atto_frame_create(r),*new_frame=atto_frame_create(r); CHECK(old_frame && new_frame);
    int64_t state=0,expected=0;
    uint64_t epoch=0;
    image old=open_image(argv[1],1);
    CHECK(atto_gen_stage(r,&old.id)==ATTO_GEN_OK && atto_gen_publish(r,old.id,epoch++)==ATTO_GEN_OK);
    for(unsigned n=0;n<1000;++n) {
        atto_frame_state a,b,out={{0},0};
        CHECK(atto_frame_begin(old_frame,&a)==ATTO_GEN_OK);
        call(&old,a,&state,&expected);
        CHECK(atto_frame_suspend(old_frame,a.token,&a)==ATTO_GEN_OK);
        atto_frame_token stale=a.token;
        image next=open_image(argv[1+(n%2==0)],n%2==0?10:1);
        CHECK(atto_gen_stage(r,&next.id)==ATTO_GEN_OK);
        CHECK(atto_gen_publish(r,next.id,epoch++)==ATTO_GEN_OK);
        CHECK(atto_gen_retire(r,old.id)==ATTO_GEN_OK);
        CHECK(atto_gen_collect(r,old.id)==ATTO_GEN_BUSY);
        CHECK(atto_frame_begin(new_frame,&b)==ATTO_GEN_OK);
        call(&next,b,&state,&expected);
        CHECK(atto_frame_finish(new_frame,b.token)==ATTO_GEN_OK);
        CHECK(atto_frame_resume(old_frame,a.token,&a)==ATTO_GEN_OK);
        call(&old,a,&state,&expected);
        CHECK(atto_gen_collect(r,old.id)==ATTO_GEN_BUSY);
        CHECK(atto_frame_resume(old_frame,stale,&out)==ATTO_GEN_STALE);
        if(n%2) {
            CHECK(atto_frame_suspend(old_frame,a.token,&a)==ATTO_GEN_OK);
            /* Completed cancellation means no later code execution. */
            CHECK(atto_frame_cancel_complete(old_frame,a.token)==ATTO_GEN_OK);
        } else CHECK(atto_frame_finish(old_frame,a.token)==ATTO_GEN_OK);
        CHECK(atto_frame_resume(old_frame,stale,&out)==ATTO_GEN_STALE);
        collect(r,&old);
        old=next;
    }
    CHECK(state==16500 && expected==16500);
    CHECK(atto_frame_destroy(old_frame)==ATTO_GEN_OK && atto_frame_destroy(new_frame)==ATTO_GEN_OK);
    CHECK(atto_gen_clear(r,epoch)==ATTO_GEN_OK && atto_gen_retire(r,old.id)==ATTO_GEN_OK);
    collect(r,&old);
    CHECK(atto_gen_destroy(r)==ATTO_GEN_OK);
    puts("1000 loaded-image cutovers; 3000 code calls; state=16500; finish/cancel retirement PASS");
    return EXIT_SUCCESS;
}
