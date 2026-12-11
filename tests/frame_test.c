#include "atto_frame.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
static void verify(atto_frame *f, atto_frame_phase phase, uint64_t gen)
{
    atto_frame_phase p; uint64_t g;
    CHECK(atto_frame_snapshot(f,&p,&g)==ATTO_GEN_OK && p==phase && g==gen);
}
int main(void)
{
    atto_generation_registry *r=atto_gen_create(); CHECK(r);
    atto_frame *f=atto_frame_create(r), *other=atto_frame_create(r); CHECK(f && other);
    uint64_t old,next,g=UINT64_MAX,epoch=0;
    CHECK(atto_frame_begin(f,&g)==ATTO_GEN_INVALID && g==UINT64_MAX);
    CHECK(atto_gen_stage(r,&old)==ATTO_GEN_OK);
    CHECK(atto_gen_publish(r,old,epoch++)==ATTO_GEN_OK);
    for (unsigned i=0;i<100000;++i) {
        CHECK(atto_frame_begin(f,&g)==ATTO_GEN_OK && g==old);
        CHECK(atto_frame_begin(f,&g)==ATTO_GEN_BUSY && g==old);
        CHECK(atto_frame_suspend(f)==ATTO_GEN_OK);
        CHECK(atto_frame_suspend(f)==ATTO_GEN_INVALID);
        CHECK(atto_frame_finish(f)==ATTO_GEN_INVALID);
        CHECK(atto_frame_destroy(f)==ATTO_GEN_BUSY);
        CHECK(atto_gen_stage(r,&next)==ATTO_GEN_OK);
        CHECK(atto_gen_publish(r,next,epoch++)==ATTO_GEN_OK);
        CHECK(atto_gen_retire(r,old)==ATTO_GEN_OK);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_BUSY);
        CHECK(atto_frame_begin(other,&g)==ATTO_GEN_OK && g==next);
        verify(f,ATTO_FRAME_SUSPENDED,old);
        CHECK(atto_frame_resume(f,&g)==ATTO_GEN_OK && g==old);
        CHECK(atto_frame_resume(f,&g)==ATTO_GEN_INVALID && g==old);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_BUSY);
        if (i%2) {
            CHECK(atto_frame_suspend(f)==ATTO_GEN_OK);
            CHECK(atto_frame_cancel_complete(f)==ATTO_GEN_OK);
        } else CHECK(atto_frame_finish(f)==ATTO_GEN_OK);
        verify(f,ATTO_FRAME_IDLE,0);
        CHECK(atto_frame_cancel_complete(f)==ATTO_GEN_INVALID);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_OK);
        CHECK(atto_frame_finish(other)==ATTO_GEN_OK);
        old=next;
    }
    /* Exhaust the bounded shared lease table, then reclaim and retry. */
    atto_frame *slots[33];
    for(unsigned i=0;i<33;++i){slots[i]=atto_frame_create(r); CHECK(slots[i]);}
    for(unsigned i=0;i<32;++i)CHECK(atto_frame_begin(slots[i],&g)==ATTO_GEN_OK && g==old);
    g=UINT64_MAX;
    CHECK(atto_frame_begin(slots[32],&g)==ATTO_GEN_LIMIT && g==UINT64_MAX);
    verify(slots[32],ATTO_FRAME_IDLE,0);
    CHECK(atto_frame_cancel_complete(slots[0])==ATTO_GEN_OK);
    CHECK(atto_frame_begin(slots[32],&g)==ATTO_GEN_OK && g==old);
    for(unsigned i=1;i<33;++i)CHECK(atto_frame_finish(slots[i])==ATTO_GEN_OK);
    for(unsigned i=0;i<33;++i)CHECK(atto_frame_destroy(slots[i])==ATTO_GEN_OK);
    CHECK(atto_frame_destroy(f)==ATTO_GEN_OK && atto_frame_destroy(other)==ATTO_GEN_OK);
    CHECK(atto_gen_clear(r,epoch)==ATTO_GEN_OK);
    CHECK(atto_gen_retire(r,old)==ATTO_GEN_OK && atto_gen_collect(r,old)==ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r)==ATTO_GEN_OK);
    puts("frame adapter: 100000 cutovers; 50000 finish; 50000 cancel-complete; 33-slot capacity case PASS");
    return EXIT_SUCCESS;
}
