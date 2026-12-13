#include <stdint.h>
#ifndef ATTO_TEST_DELTA
#error "image delta required"
#endif
/* Trusted test-only, separately compiled native image. */
int64_t atto_test_step(int64_t *state)
{
    *state += ATTO_TEST_DELTA;
    return *state;
}
