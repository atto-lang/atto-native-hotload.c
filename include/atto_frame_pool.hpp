#ifndef ATTO_FRAME_POOL_HPP
#define ATTO_FRAME_POOL_HPP
#include "atto_frame_pool.h"

namespace atto {
/* Trusted C++ boundary. No exception object, exception_ptr or guest pointer
 * may escape. Ordinary C++ exceptions must unwind completely (including the
 * exception object's destructor) before cleanup is called. Forced unwinding,
 * pthread_cancel, longjmp, hardware faults and throwing destructors are not
 * supported. Cleanup returns true ONLY after all logical obligations drain.
 * A failed/throwing cleanup leaves the frame pinned; the scheduler must
 * retry cleanup, not reexecute the failed guest step. */
enum class step_failure { none, cleaned, cleanup_pending };
using cleanup_fn = bool (*)(void*, void*);
struct cxx_step_result {
    atto_pool_step_result step{};
    step_failure failure = step_failure::none;
};
namespace detail {
struct cxx_call {
    atto_pool_step_fn guest;
    cleanup_fn cleanup;
    void* context;
    step_failure failure = step_failure::none;
};
inline atto_step_outcome cxx_trampoline(void* resource, void* opaque) noexcept {
    auto& call = *static_cast<cxx_call*>(opaque);
    try {
        return call.guest(resource, call.context);
    } catch (...) {
        // Do not retain the exception: its destructor may be in the image.
    }
    // The catch scope has ended. All guest exception destructors ran while
    // the execution guard and original executable lease were still held.
    try {
        if (call.cleanup && call.cleanup(resource, call.context)) {
            call.failure = step_failure::cleaned;
            return ATTO_STEP_ABORT_CLEANED;
        }
    } catch (...) {
        // A cleanup exception also dies before returning to C.
    }
    call.failure = step_failure::cleanup_pending;
    return ATTO_STEP_RETAIN;
}
} // namespace detail
inline atto_gen_status step_owned_cxx(atto_frame_pool* pool, atto_frame_handle h,
    atto_frame_token token, atto_pool_step_fn guest, cleanup_fn cleanup,
    void* context, cxx_step_result* out) noexcept {
    if (!guest || !out) return ATTO_GEN_INVALID;
    detail::cxx_call call{guest, cleanup, context};
    cxx_step_result result;
    const auto status = atto_pool_step_owned(pool, h, token,
        detail::cxx_trampoline, &call, &result.step);
    if (status == ATTO_GEN_OK) {
        result.failure = call.failure;
        *out = result;
    }
    return status;
}
} // namespace atto
#endif
