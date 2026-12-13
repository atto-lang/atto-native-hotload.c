#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
typedef struct { atto_generation_registry *r; uint64_t id; unsigned calls; } resource;
static int dispose(void *p)
{
    resource *v = p;
    uint64_t id, epoch;
    CHECK(atto_gen_current(v->r, &id, &epoch) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(v->r, v->id) == ATTO_GEN_BUSY);
    CHECK(atto_gen_stage_owned(v->r, v, dispose, &id) == ATTO_GEN_INVALID);
    return ++v->calls == 1;
}
int main(void)
{
    atto_image_descriptor_v1 d = {ATTO_IMAGE_MAGIC_V1, ATTO_IMAGE_ABI_V1, 1, 10, 20, 0, 30};
    atto_image_descriptor_v1 bad = d;
    bad.state_schema_id++;
    for (unsigned i = 0; i < 256; ++i) {
        atto_generation_registry *r = atto_gen_create_checked_v1(&d);
        CHECK(r);
        resource v = {.r = r};
        int image = 42;
        uint64_t id = 999, next;
        atto_gen_lease p, c, unused = {0};
        void *out = NULL;
        CHECK(atto_gen_stage(r,&id) == ATTO_GEN_INVALID && id == 999);
        CHECK(atto_gen_stage_image(r,&image,&id) == ATTO_GEN_INVALID && id == 999);
        CHECK(atto_gen_stage_owned(r,&v,dispose,&id) == ATTO_GEN_INVALID && id == 999);
        CHECK(atto_gen_stage_checked_owned_v1(r,&v,dispose,&bad,&id) == ATTO_GEN_INVALID && id == 999);
        CHECK(atto_gen_stage_checked_owned_v1(r,&v,dispose,&d,&v.id) == ATTO_GEN_OK);
        CHECK(atto_gen_stage_checked_image_v1(r,&v,&d,&id) == ATTO_GEN_INVALID && id == 999);
        CHECK(atto_gen_pin_for_schema(r,v.id,11,&unused) == ATTO_GEN_INVALID && !unused.ticket);
        CHECK(atto_gen_pin_for_schema(r,v.id,10,&p) == ATTO_GEN_OK);
        CHECK(atto_gen_publish(r,v.id,0) == ATTO_GEN_OK);
        CHECK(atto_gen_stage_checked_image_v1(r,&image,&d,&next) == ATTO_GEN_OK);
        CHECK(atto_gen_publish(r,next,1) == ATTO_GEN_OK);
        CHECK(atto_gen_retire(r,v.id) == ATTO_GEN_OK);
        CHECK(atto_gen_pin(r,v.id,&unused) == ATTO_GEN_INVALID);
        CHECK(atto_gen_retain(r,p,&c,&id) == ATTO_GEN_OK && id == v.id);
        CHECK(atto_gen_release(r,p) == ATTO_GEN_OK);
        CHECK(atto_gen_owned_resource(r,c,&out) == ATTO_GEN_OK && out == &v);
        CHECK(atto_gen_collect_image(r,v.id,&out) == ATTO_GEN_INVALID && out == &v);
        CHECK(atto_gen_collect(r,v.id) == ATTO_GEN_BUSY && v.calls == 0);
        CHECK(atto_gen_release(r,c) == ATTO_GEN_OK);
        CHECK(atto_gen_collect(r,v.id) == ATTO_GEN_DISPOSE_FAILED && v.calls == 1);
        CHECK(atto_gen_stage_checked_image_v1(r,&v,&d,&id) == ATTO_GEN_INVALID);
        CHECK(atto_gen_collect(r,v.id) == ATTO_GEN_OK && v.calls == 2);
        CHECK(atto_gen_clear(r,2) == ATTO_GEN_OK);
        CHECK(atto_gen_retire(r,next) == ATTO_GEN_OK);
        CHECK(atto_gen_collect(r,next) == ATTO_GEN_INVALID);
        CHECK(atto_gen_collect_image(r,next,&out) == ATTO_GEN_OK && out == &image);
        CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    }
    puts("256 unified checked-admission, derived-lease and disposal rounds passed");
    return 0;
}
