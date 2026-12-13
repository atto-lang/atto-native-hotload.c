#ifndef ATTO_FRAME_H
#define ATTO_FRAME_H
#include "atto_generation.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct atto_frame atto_frame;
typedef enum { ATTO_FRAME_IDLE = 0, ATTO_FRAME_RUNNING, ATTO_FRAME_SUSPENDED } atto_frame_phase;
typedef struct {
    const atto_generation_registry *owner;
    uint64_t incarnation, transition;
} atto_frame_token;
typedef struct { atto_frame_token token; uint64_t generation; } atto_frame_state;
/* Experimental serialized frame adapter. The registry must outlive every
 * frame, including idle frames. All calls share external serialization.
 * Tokens expire at registry destruction. Callbacks must not dereference a
 * destroyed frame. Tokens fence old incarnations and old suspension cycles;
 * they are not authentication or a substitute for scheduler synchronization.
 * Successful begin/suspend/resume returns a fresh token. Finish and
 * cancel_complete require the current token and completed execution/cleanup,
 * not merely a cancellation request. No executable mapping is owned here. */
atto_frame *atto_frame_create(atto_generation_registry *registry);
atto_gen_status atto_frame_destroy(atto_frame *frame);
atto_gen_status atto_frame_begin(atto_frame *frame, atto_frame_state *out);
atto_gen_status atto_frame_suspend(atto_frame *frame, atto_frame_token token, atto_frame_state *out);
atto_gen_status atto_frame_resume(atto_frame *frame, atto_frame_token token, atto_frame_state *out);
atto_gen_status atto_frame_finish(atto_frame *frame, atto_frame_token token);
/* Cooperative, idempotent request scoped to the current incarnation. The
 * current transition token is required for both request and observation.
 * The flag survives suspend/resume and never releases the lease. It does not
 * prohibit guest cleanup or natural completion; the scheduler owns that policy. */
atto_gen_status atto_frame_request_cancel(atto_frame *frame, atto_frame_token token);
atto_gen_status atto_frame_cancel_requested(const atto_frame *frame, atto_frame_token token, int *out);
atto_gen_status atto_frame_cancel_complete(atto_frame *frame, atto_frame_token token);
/* Synchronous borrowed access while the current frame is running. The
 * visitor must not reenter, suspend, retain the resource, or release the frame. */
typedef void (*atto_frame_visit_fn)(void *resource, void *context);
atto_gen_status atto_frame_visit_owned(atto_frame *frame, atto_frame_token token,
                                      atto_frame_visit_fn visit, void *context);
atto_gen_status atto_frame_snapshot(const atto_frame *frame, atto_frame_phase *phase, uint64_t *generation);
#ifdef __cplusplus
}
#endif
#endif
