#include <stdatomic.h>
#include <stdint.h>
#include <sched.h>
#ifndef ATTO_TEST_DELTA
#error "image delta required"
#endif
int64_t atto_test_gated_step(int64_t *state, atomic_int *entered, atomic_int *proceed)
{
    atomic_store(entered,1);
    while (!atomic_load(proceed)) sched_yield();
    *state += ATTO_TEST_DELTA;
    return *state;
}
