#include "atto_image.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)

int main(void)
{
    atto_image_descriptor_v1 a = {ATTO_IMAGE_MAGIC_V1, 1, 1, 17, 23, 0, 31};
    atto_image_descriptor_v1 b = a;
    CHECK(atto_image_validate_v1(NULL) == ATTO_IMAGE_INVALID);
    CHECK(atto_image_compatible_v1(&a, NULL) == ATTO_IMAGE_INVALID);
    CHECK(atto_image_compatible_v1(NULL, &a) == ATTO_IMAGE_INVALID);
    CHECK(atto_image_compatible_v1(&a, &b) == ATTO_IMAGE_OK);
    const uint64_t counts[] = {0, 1, 2, 4095, 4096, 4097, UINT64_MAX};
    const uint64_t flags[] = {0, 1, 2, 3, UINT64_MAX};
    unsigned cases = 0;
    for (unsigned i = 0; i < sizeof counts / sizeof counts[0]; ++i)
        for (unsigned j = 0; j < sizeof flags / sizeof flags[0]; ++j)
            for (unsigned bits = 0; bits < 32; ++bits) {
                b = a;
                b.field_count = counts[i];
                b.flags = flags[j];
                if (bits & 1) b.magic ^= 1;
                if (bits & 2) b.abi_version = 2;
                if (bits & 4) b.state_schema_id = 18;
                if (bits & 8) b.protocol_id = 24;
                if (bits & 16) b.supervisor_protocol_id = 0;
                int valid = !(bits & 19) && counts[i] >= 1 && counts[i] <= 4096 && flags[j] <= 1;
                atto_image_status expected = !valid ? ATTO_IMAGE_INVALID :
                    (bits || counts[i] != 1 || flags[j]) ? ATTO_IMAGE_INCOMPATIBLE : ATTO_IMAGE_OK;
                CHECK(atto_image_validate_v1(&b) == (valid ? ATTO_IMAGE_OK : ATTO_IMAGE_INVALID));
                CHECK(atto_image_compatible_v1(&a, &b) == expected);
                CHECK(atto_image_compatible_v1(&b, &a) == expected);
                ++cases;
            }
    b = a;
    b.supervisor_protocol_id = 32;
    CHECK(atto_image_compatible_v1(&a, &b) == ATTO_IMAGE_INCOMPATIBLE);
    b = a;
    b.flags = 1;
    CHECK(atto_image_validate_v1(&b) == ATTO_IMAGE_OK);
    CHECK(atto_image_compatible_v1(&b, &b) == ATTO_IMAGE_INCOMPATIBLE);
    printf("descriptor compatibility: %u combinations, ordered checks passed\n", cases);
    return EXIT_SUCCESS;
}
