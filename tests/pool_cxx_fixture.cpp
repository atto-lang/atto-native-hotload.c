#include "atto_frame_pool.h"
#include "pool_cxx_fixture.hpp"
#include <thread>
#ifndef ATTO_TEST_DELTA
#error "image delta required"
#endif
static void gate(fixture_state& s, int stage) noexcept {
    s.entered.store(stage);
    while (s.proceed.load() < stage) std::this_thread::yield();
}
struct stack_guard {
    fixture_state& s;
    ~stack_guard() noexcept { ++s.stack_drops; gate(s, 1); }
};
struct guest_failure {
    fixture_state& s;
    ~guest_failure() noexcept { ++s.exception_drops; gate(s, 2); }
};
extern "C" atto_step_outcome atto_test_throw(void*, void* raw) {
    auto& s = *static_cast<fixture_state*>(raw);
    stack_guard guard{s};
    s.delta = ATTO_TEST_DELTA;
    throw guest_failure{s};
}
extern "C" bool atto_test_cleanup(void*, void* raw) {
    auto& s = *static_cast<fixture_state*>(raw);
    ++s.cleanups;
    gate(s, 3);
    if (s.cleanup_fails) throw 7;
    return s.stack_drops == 1 && s.exception_drops == 1;
}
extern "C" atto_step_outcome atto_test_normal(void*, void* raw) {
    auto& s = *static_cast<fixture_state*>(raw);
    s.delta = ATTO_TEST_DELTA;
    return ATTO_STEP_FINISH;
}
