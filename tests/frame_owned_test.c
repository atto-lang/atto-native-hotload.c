#include "atto_frame.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(EXIT_FAILURE); } } while (0)
static unsigned visits,disposals;
static void visit(void *resource,void *context)
{
    CHECK(resource==context); ++visits;
}
static int dispose(void *resource) { CHECK(resource); ++disposals; return 0; }
int main(void)
{
    atto_generation_registry *r=atto_gen_create(); CHECK(r);
    atto_frame *a=atto_frame_create(r),*b=atto_frame_create(r); CHECK(a && b);
    int first=1,second=2; void *old=&first,*next=&second,*tmp;
    uint64_t old_id,next_id,epoch=0;
    CHECK(atto_gen_stage_owned(r,old,dispose,&old_id)==ATTO_GEN_OK);
    CHECK(atto_gen_publish(r,old_id,epoch++)==ATTO_GEN_OK);
    for(unsigned i=0;i<100000;++i) {
        atto_frame_state x,y; unsigned before=visits;
        CHECK(atto_frame_begin(a,&x)==ATTO_GEN_OK);
        CHECK(atto_frame_visit_owned(a,x.token,visit,old)==ATTO_GEN_OK && visits==before+1);
        atto_frame_token run=x.token;
        CHECK(atto_frame_suspend(a,x.token,&x)==ATTO_GEN_OK);
        CHECK(atto_frame_visit_owned(a,run,visit,old)==ATTO_GEN_STALE);
        CHECK(atto_frame_visit_owned(a,x.token,visit,old)==ATTO_GEN_INVALID && visits==before+1);
        CHECK(atto_gen_stage_owned(r,next,dispose,&next_id)==ATTO_GEN_OK);
        CHECK(atto_gen_publish(r,next_id,epoch++)==ATTO_GEN_OK);
        CHECK(atto_gen_retire(r,old_id)==ATTO_GEN_OK);
        CHECK(atto_gen_collect(r,old_id)==ATTO_GEN_BUSY && disposals==i);
        CHECK(atto_frame_begin(b,&y)==ATTO_GEN_OK);
        CHECK(atto_frame_visit_owned(b,y.token,visit,next)==ATTO_GEN_OK);
        CHECK(atto_frame_resume(a,x.token,&x)==ATTO_GEN_OK);
        CHECK(atto_frame_visit_owned(a,y.token,visit,old)==ATTO_GEN_STALE);
        CHECK(atto_frame_visit_owned(a,run,visit,old)==ATTO_GEN_STALE);
        CHECK(atto_frame_visit_owned(a,x.token,visit,old)==ATTO_GEN_OK && visits==before+3);
        CHECK(atto_frame_finish(a,x.token)==ATTO_GEN_OK);
        CHECK(atto_frame_visit_owned(a,x.token,visit,old)==ATTO_GEN_STALE);
        CHECK(atto_gen_collect(r,old_id)==ATTO_GEN_OK && disposals==i+1);
        CHECK(atto_frame_finish(b,y.token)==ATTO_GEN_OK);
        tmp=old;old=next;next=tmp;old_id=next_id;
    }
    CHECK(visits==300000 && disposals==100000);
    CHECK(atto_frame_destroy(a)==ATTO_GEN_OK && atto_frame_destroy(b)==ATTO_GEN_OK);
    CHECK(atto_gen_clear(r,epoch)==ATTO_GEN_OK && atto_gen_retire(r,old_id)==ATTO_GEN_OK);
    CHECK(atto_gen_collect(r,old_id)==ATTO_GEN_OK && disposals==100001);
    CHECK(atto_gen_destroy(r)==ATTO_GEN_OK);
    puts("frame owned visitor: 100000 cutovers, 300000 admitted visits, stale/suspended refusals PASS");
    return EXIT_SUCCESS;
}
