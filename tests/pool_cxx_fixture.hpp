#ifndef ATTO_POOL_CXX_FIXTURE_HPP
#define ATTO_POOL_CXX_FIXTURE_HPP
#include <atomic>
struct fixture_state {
    std::atomic<int> entered{0}, proceed{0};
    unsigned stack_drops = 0, exception_drops = 0, cleanups = 0;
    int delta = 0;
    bool cleanup_fails = false;
};
#endif
