#include "atto_frame.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
static void verify(atto_frame *f, atto_frame_phase phase, uint64_t gen)
{
    atto_frame_phase p; uint64_t g;
    CHECK(atto_frame_snapshot(f,&p,&g)==ATTO_GEN_OK && p==phase && g==gen);
}
static const atto_frame_state sentinel = {{NULL,UINT64_MAX,UINT64_MAX},UINT64_MAX};
static void unchanged(atto_frame_state s)
{
    CHECK(!s.token.owner && s.token.incarnation==UINT64_MAX && s.token.transition==UINT64_MAX && s.generation==UINT64_MAX);
}
int main(void)
{
    atto_generation_registry *r=atto_gen_create(), *foreign=atto_gen_create(); CHECK(r && foreign);
    atto_frame *f=atto_frame_create(r), *other=atto_frame_create(r); CHECK(f && other);
    uint64_t old,next,epoch=0;
    atto_frame_state a=sentinel,b=sentinel,out=sentinel;
    atto_frame_token prior={0};
    CHECK(atto_frame_begin(f,&out)==ATTO_GEN_INVALID); unchanged(out);
    CHECK(atto_gen_stage(r,&old)==ATTO_GEN_OK);
    CHECK(atto_gen_publish(r,old,epoch++)==ATTO_GEN_OK);
    for (unsigned i=0;i<100000;++i) {
        CHECK(atto_frame_begin(f,&a)==ATTO_GEN_OK && a.generation==old);
        CHECK(a.token.incarnation>prior.incarnation && a.token.transition==1);
        CHECK(atto_frame_begin(f,&out)==ATTO_GEN_BUSY); unchanged(out);
        CHECK(atto_frame_suspend(f,a.token,&a)==ATTO_GEN_OK);
        atto_frame_token suspended=a.token;
        CHECK(atto_frame_suspend(f,a.token,&out)==ATTO_GEN_INVALID); unchanged(out);
        CHECK(atto_frame_finish(f,a.token)==ATTO_GEN_INVALID);
        CHECK(atto_frame_destroy(f)==ATTO_GEN_BUSY);
        CHECK(atto_gen_stage(r,&next)==ATTO_GEN_OK);
        CHECK(atto_gen_publish(r,next,epoch++)==ATTO_GEN_OK);
        CHECK(atto_gen_retire(r,old)==ATTO_GEN_OK);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_BUSY);
        CHECK(atto_frame_begin(other,&b)==ATTO_GEN_OK && b.generation==next);
        CHECK(atto_frame_suspend(other,b.token,&b)==ATTO_GEN_OK);
        CHECK(b.token.transition==a.token.transition);
        CHECK(atto_frame_resume(f,b.token,&out)==ATTO_GEN_STALE); unchanged(out);
        CHECK(atto_frame_resume(other,b.token,&b)==ATTO_GEN_OK && b.generation==next);
        atto_frame_token alien=a.token; alien.owner=foreign;
        CHECK(atto_frame_resume(f,alien,&out)==ATTO_GEN_INVALID); unchanged(out);
        if (i) {
            CHECK(atto_frame_resume(f,prior,&out)==ATTO_GEN_STALE); unchanged(out);
            CHECK(atto_frame_cancel_complete(f,prior)==ATTO_GEN_STALE);
        }
        verify(f,ATTO_FRAME_SUSPENDED,old);
        CHECK(atto_frame_resume(f,a.token,&a)==ATTO_GEN_OK && a.generation==old);
        CHECK(atto_frame_resume(f,suspended,&out)==ATTO_GEN_STALE); unchanged(out);
        CHECK(atto_frame_resume(f,a.token,&out)==ATTO_GEN_INVALID); unchanged(out);
        CHECK(atto_frame_suspend(f,a.token,&a)==ATTO_GEN_OK);
        CHECK(atto_frame_resume(f,suspended,&out)==ATTO_GEN_STALE); unchanged(out);
        CHECK(atto_frame_cancel_complete(f,suspended)==ATTO_GEN_STALE);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_BUSY);
        prior=suspended;
        if (i%2) CHECK(atto_frame_cancel_complete(f,a.token)==ATTO_GEN_OK);
        else {
            CHECK(atto_frame_resume(f,a.token,&a)==ATTO_GEN_OK && a.generation==old);
            CHECK(atto_frame_finish(f,a.token)==ATTO_GEN_OK);
        }
        verify(f,ATTO_FRAME_IDLE,0);
        CHECK(atto_frame_cancel_complete(f,prior)==ATTO_GEN_STALE);
        CHECK(atto_gen_collect(r,old)==ATTO_GEN_OK);
        CHECK(atto_frame_finish(other,b.token)==ATTO_GEN_OK);
        old=next;
    }
    atto_frame *slots[33]; atto_frame_state tokens[33];
    for(unsigned i=0;i<33;++i){slots[i]=atto_frame_create(r); CHECK(slots[i]);}
    for(unsigned i=0;i<32;++i)CHECK(atto_frame_begin(slots[i],&tokens[i])==ATTO_GEN_OK && tokens[i].generation==old);
    CHECK(atto_frame_begin(slots[32],&out)==ATTO_GEN_LIMIT); unchanged(out);
    verify(slots[32],ATTO_FRAME_IDLE,0);
    CHECK(atto_frame_cancel_complete(slots[0],tokens[0].token)==ATTO_GEN_OK);
    CHECK(atto_frame_begin(slots[32],&tokens[32])==ATTO_GEN_OK && tokens[32].generation==old);
    for(unsigned i=1;i<33;++i)CHECK(atto_frame_finish(slots[i],tokens[i].token)==ATTO_GEN_OK);
    for(unsigned i=0;i<33;++i)CHECK(atto_frame_destroy(slots[i])==ATTO_GEN_OK);
    CHECK(atto_frame_destroy(f)==ATTO_GEN_OK && atto_frame_destroy(other)==ATTO_GEN_OK);
    CHECK(atto_gen_clear(r,epoch)==ATTO_GEN_OK);
    CHECK(atto_gen_retire(r,old)==ATTO_GEN_OK && atto_gen_collect(r,old)==ATTO_GEN_OK);
    CHECK(atto_gen_destroy(r)==ATTO_GEN_OK && atto_gen_destroy(foreign)==ATTO_GEN_OK);
    puts("frame fencing: 100000 cutovers, 200000 suspensions, stale callbacks rejected, capacity recovery PASS");
    return EXIT_SUCCESS;
}
