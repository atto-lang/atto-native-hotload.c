#include "atto_generation.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)
int main(void)
{
    atto_image_descriptor_v1 d = {ATTO_IMAGE_MAGIC_V1, 1, 1, 17, 23, 0, 31};
    atto_image_descriptor_v1 bad = d;
    bad.flags = 1;
    CHECK(!atto_gen_create_checked_v1(&bad));
    bad = d; bad.state_schema_id = 0;
    CHECK(!atto_gen_create_checked_v1(&bad));
    CHECK(!atto_gen_create_checked_v1(NULL));
    atto_generation_registry *r = atto_gen_create_checked_v1(&d);
    atto_generation_registry *legacy = atto_gen_create();
    CHECK(r && legacy);
    int images[2];
    uint64_t a = 999, b = 999, id, epoch;
    CHECK(atto_gen_stage(r, &a) == ATTO_GEN_INVALID && a == 999);
    CHECK(atto_gen_stage_image(r, &images[0], &a) == ATTO_GEN_INVALID && a == 999);
    CHECK(atto_gen_stage_checked_image_v1(legacy, &images[0], &d, &a) == ATTO_GEN_INVALID && a == 999);
    CHECK(atto_gen_destroy(legacy) == ATTO_GEN_OK);
    bad = d; bad.protocol_id++;
    CHECK(atto_gen_stage_checked_image_v1(r, &images[0], &bad, &a) == ATTO_GEN_INVALID && a == 999);
    bad = d; bad.supervisor_protocol_id++;
    CHECK(atto_gen_stage_checked_image_v1(r, &images[0], &bad, &a) == ATTO_GEN_INVALID && a == 999);
    bad = d; bad.state_schema_id++;
    CHECK(atto_gen_stage_checked_image_v1(r, &images[0], &bad, &a) == ATTO_GEN_INVALID && a == 999);
    CHECK(atto_gen_stage_checked_image_v1(r, &images[0], &d, &a) == ATTO_GEN_OK && a == 1);
    bad = d; d.state_schema_id++;
    CHECK(atto_gen_stage_checked_image_v1(r, &images[1], &d, &b) == ATTO_GEN_INVALID && b == 999);
    CHECK(atto_gen_stage_checked_image_v1(r, &images[1], &bad, &b) == ATTO_GEN_OK && b == 2);
    CHECK(atto_gen_stage_checked_image_v1(r, &images[1], &bad, &id) == ATTO_GEN_INVALID);
    CHECK(atto_gen_publish(r, a, 0) == ATTO_GEN_OK);
    atto_gen_lease pin = {0};
    CHECK(atto_gen_pin_for_schema(r, a, d.state_schema_id, &pin) == ATTO_GEN_INVALID && !pin.ticket);
    CHECK(atto_gen_pin_for_schema(r, a, bad.state_schema_id, &pin) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, b, 1) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, a) == ATTO_GEN_OK);
    void *image = NULL;
    CHECK(atto_gen_collect_image(r, a, &image) == ATTO_GEN_BUSY && !image);
    CHECK(atto_gen_image_for_lease(r, pin, &image) == ATTO_GEN_OK && image == &images[0]);
    CHECK(atto_gen_release(r, pin) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(r, a, &image) == ATTO_GEN_OK && image == &images[0]);
    CHECK(atto_gen_clear(r, 2) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, b) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(r, b, &image) == ATTO_GEN_OK && image == &images[1]);
    CHECK(atto_gen_current(r, &id, &epoch) == ATTO_GEN_OK && id == 0 && epoch == 3);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    puts("checked registry admission passed");
    return EXIT_SUCCESS;
}
