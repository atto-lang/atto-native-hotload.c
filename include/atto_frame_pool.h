#ifndef ATTO_FRAME_POOL_H
#define ATTO_FRAME_POOL_H
#include "atto_frame.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct atto_frame_pool atto_frame_pool;
typedef struct { const atto_frame_pool *owner; uint64_t id; } atto_frame_handle;
/* Experimental synchronized pool. One mutex coordinates all registry and frame
 * operations. Handles are non-reusable within one pool lifetime. Callbacks
 * use handles, not frame addresses. The pool itself must outlive all calls,
 * including queued callbacks; destroy requires external quiescence. No
 * scheduler or hard real-time guarantee. */
atto_frame_pool *atto_pool_create(void);
/* Checked pool admits only compatible managed images. Baseline is copied;
 * raw staging is rejected. Same-schema synchronous profile only. */
atto_frame_pool *atto_pool_create_checked_v1(const atto_image_descriptor_v1 *baseline);
atto_gen_status atto_pool_stage_checked_owned_v1(atto_frame_pool *p, void *resource,
    atto_gen_dispose_fn disposer, const atto_image_descriptor_v1 *descriptor, uint64_t *id);
atto_gen_status atto_pool_destroy(atto_frame_pool *p);
atto_gen_status atto_pool_stage(atto_frame_pool *p, uint64_t *id);
/* Ownership and retry contract as atto_gen_stage_owned. Unlike the bare
 * ledger's old serialized prototype, the pool calls disposers outside its lock. Disposers may call pool
 * operations but must return normally and must not destroy the pool. Separate
 * generations may dispose concurrently; callbacks must synchronize shared
 * state. The disposing generation stays reserved (including its resource
 * identity); concurrent collection of it returns BUSY. */
atto_gen_status atto_pool_stage_owned(atto_frame_pool *p, void *resource, atto_gen_dispose_fn dispose, uint64_t *id);
atto_gen_status atto_pool_publish(atto_frame_pool *p, uint64_t id, uint64_t epoch);
atto_gen_status atto_pool_clear(atto_frame_pool *p, uint64_t epoch);
atto_gen_status atto_pool_current(atto_frame_pool *p, uint64_t *id, uint64_t *epoch);
atto_gen_status atto_pool_retire(atto_frame_pool *p, uint64_t id);
atto_gen_status atto_pool_collect(atto_frame_pool *p, uint64_t id);
atto_gen_status atto_pool_open(atto_frame_pool *p, atto_frame_handle *out);
atto_gen_status atto_pool_close(atto_frame_pool *p, atto_frame_handle h);
atto_gen_status atto_pool_begin(atto_frame_pool *p, atto_frame_handle h, atto_frame_state *out);
atto_gen_status atto_pool_suspend(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t, atto_frame_state *out);
atto_gen_status atto_pool_resume(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t, atto_frame_state *out);
atto_gen_status atto_pool_finish(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t);
/* A cooperative request is not completion. Both request and observation
 * may run during guest execution, even from the visitor itself. They require
 * the current token; stale/foreign tokens cannot affect another incarnation.
 * Neither operation changes the phase or releases an executable lease. */
atto_gen_status atto_pool_request_cancel(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t);
atto_gen_status atto_pool_cancel_requested(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t, int *out);
atto_gen_status atto_pool_cancel_complete(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t);
/* The visitor runs outside the mutex, while the frame's existing lease
 * remains pinned. Except for cancellation request and observation, frame
 * operations on this handle return BUSY during the call, including completed
 * cancellation; other handles can progress.
 * The visitor must return normally, never retain the borrowed resource,
 * and never destroy the pool. Thread cancellation/longjmp are unsupported. */
atto_gen_status atto_pool_visit_owned(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t,
                                     atto_frame_visit_fn visit, void *context);
/* Trusted scheduler trampoline: report an outcome only after all guest
 * execution on this thread has returned. RETAIN keeps the current token
 * and lease (including pending error cleanup); SUSPEND returns a fresh
 * token; FINISH and ABORT_CLEANED release the lease. ABORT_CLEANED means
 * all guest cleanup is complete, not simply a panic or cancel request.
 * The execution guard remains held until the outcome is settled under the
 * pool mutex. The callback has the same lifetime/normal-return contract as
 * visit_owned. On invalid outcome or failed settlement the lease remains
 * pinned and out is unchanged. Cancellation requests remain advisory. */
typedef enum {
    ATTO_STEP_RETAIN = 0, ATTO_STEP_SUSPEND, ATTO_STEP_FINISH,
    ATTO_STEP_ABORT_CLEANED
} atto_step_outcome;
typedef atto_step_outcome (*atto_pool_step_fn)(void *resource, void *context);
typedef struct {
    atto_step_outcome outcome;
    atto_frame_state suspended; /* zero except after SUSPEND */
} atto_pool_step_result;
atto_gen_status atto_pool_step_owned(atto_frame_pool *p, atto_frame_handle h,
                                    atto_frame_token t, atto_pool_step_fn step,
                                    void *context, atto_pool_step_result *out);
atto_gen_status atto_pool_snapshot(atto_frame_pool *p, atto_frame_handle h, atto_frame_phase *phase, uint64_t *generation);
#ifdef __cplusplus
}
#endif
#endif
