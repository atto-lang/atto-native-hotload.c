#include "atto_frame_pool.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
typedef struct { atto_frame_pool *pool; uint64_t id; unsigned calls, value; } resource;
static int drop(void *ptr)
{
    resource *r = ptr;
    uint64_t id, epoch;
    CHECK(atto_pool_current(r->pool,&id,&epoch)==ATTO_GEN_OK);
    CHECK(atto_pool_collect(r->pool,r->id)==ATTO_GEN_BUSY);
    return ++r->calls == 1;
}
static atto_step_outcome step(void *ptr, void *ctx)
{
    resource *r = ptr;
    CHECK(r->value == *(unsigned *)ctx && r->calls == 0);
    return ATTO_STEP_SUSPEND;
}
static void visit(void *ptr, void *ctx)
{
    resource *r = ptr;
    CHECK(r->value == *(unsigned *)ctx && r->calls == 0);
}
int main(void)
{
    atto_image_descriptor_v1 base = {ATTO_IMAGE_MAGIC_V1, ATTO_IMAGE_ABI_V1, 1, 10, 20, 0, 30};
    CHECK(!atto_pool_create_checked_v1(NULL));
    for(unsigned i=0;i<256;++i) {
        atto_image_descriptor_v1 d=base, bad=base;
        bad.state_schema_id++;
        atto_frame_pool *p=atto_pool_create_checked_v1(&d); CHECK(p);
        d.state_schema_id=999; /* registry owns a copy */
        resource a={.pool=p,.value=1}, b={.pool=p,.value=2};
        uint64_t id=999, epoch;
        atto_frame_handle h,k;
        atto_frame_state x,y;
        atto_pool_step_result result;
        unsigned one=1,two=2;
        CHECK(atto_pool_stage(p,&id)==ATTO_GEN_INVALID && id==999);
        CHECK(atto_pool_stage_owned(p,&a,drop,&id)==ATTO_GEN_INVALID && id==999);
        CHECK(atto_pool_stage_checked_owned_v1(p,&a,drop,&bad,&id)==ATTO_GEN_INVALID && id==999);
        CHECK(atto_pool_stage_checked_owned_v1(p,&a,drop,&base,&a.id)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(p,a.id,0)==ATTO_GEN_OK);
        CHECK(atto_pool_open(p,&h)==ATTO_GEN_OK && atto_pool_open(p,&k)==ATTO_GEN_OK);
        CHECK(atto_pool_begin(p,h,&x)==ATTO_GEN_OK && x.generation==a.id);
        CHECK(atto_pool_step_owned(p,h,x.token,step,&one,&result)==ATTO_GEN_OK);
        CHECK(result.outcome==ATTO_STEP_SUSPEND && result.suspended.generation==a.id);
        CHECK(atto_pool_stage_checked_owned_v1(p,&b,drop,&bad,&id)==ATTO_GEN_INVALID && id==999);
        CHECK(atto_pool_current(p,&id,&epoch)==ATTO_GEN_OK && id==a.id && epoch==1);
        CHECK(atto_pool_stage_checked_owned_v1(p,&b,drop,&base,&b.id)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(p,b.id,1)==ATTO_GEN_OK && atto_pool_retire(p,a.id)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,a.id)==ATTO_GEN_BUSY && a.calls==0);
        CHECK(atto_pool_begin(p,k,&y)==ATTO_GEN_OK && y.generation==b.id);
        CHECK(atto_pool_visit_owned(p,k,y.token,visit,&two)==ATTO_GEN_OK);
        CHECK(atto_pool_finish(p,k,y.token)==ATTO_GEN_OK);
        CHECK(atto_pool_resume(p,h,x.token,&x)==ATTO_GEN_STALE);
        x=result.suspended;
        CHECK(atto_pool_request_cancel(p,h,x.token)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,a.id)==ATTO_GEN_BUSY);
        CHECK(atto_pool_resume(p,h,x.token,&x)==ATTO_GEN_OK && x.generation==a.id);
        CHECK(atto_pool_visit_owned(p,h,x.token,visit,&one)==ATTO_GEN_OK);
        CHECK(atto_pool_cancel_complete(p,h,x.token)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,a.id)==ATTO_GEN_DISPOSE_FAILED && a.calls==1);
        CHECK(atto_pool_collect(p,a.id)==ATTO_GEN_OK && a.calls==2);
        CHECK(atto_pool_collect(p,a.id)==ATTO_GEN_INVALID);
        CHECK(atto_pool_close(p,h)==ATTO_GEN_OK && atto_pool_close(p,k)==ATTO_GEN_OK);
        CHECK(atto_pool_clear(p,2)==ATTO_GEN_OK && atto_pool_retire(p,b.id)==ATTO_GEN_OK);
        CHECK(atto_pool_collect(p,b.id)==ATTO_GEN_DISPOSE_FAILED && b.calls==1);
        CHECK(atto_pool_collect(p,b.id)==ATTO_GEN_OK && b.calls==2);
        CHECK(atto_pool_destroy(p)==ATTO_GEN_OK);
    }
    puts("256 checked pool cutovers, suspension, cancellation and disposal retry rounds passed");
    return 0;
}
