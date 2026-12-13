#include "atto_image.h"
#include <stdatomic.h>
#include <stdint.h>
#include <sched.h>
#ifndef ATTO_TEST_DELTA
#error delta required
#endif
#ifndef ATTO_TEST_SCHEMA
#define ATTO_TEST_SCHEMA 10
#endif
const atto_image_descriptor_v1 atto_test_descriptor = {
    ATTO_IMAGE_MAGIC_V1, ATTO_IMAGE_ABI_V1, 1, ATTO_TEST_SCHEMA, 20, 0, 30
};
int64_t atto_test_checked_step(int64_t *state, atomic_int *entered, atomic_int *proceed)
{
    atomic_store(entered, 1);
    while (!atomic_load(proceed)) sched_yield();
    *state += ATTO_TEST_DELTA;
    return *state;
}
