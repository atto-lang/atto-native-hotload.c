#ifndef ATTO_FRAME_H
#define ATTO_FRAME_H
#include "atto_generation.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct atto_frame atto_frame;
typedef enum { ATTO_FRAME_IDLE = 0, ATTO_FRAME_RUNNING, ATTO_FRAME_SUSPENDED } atto_frame_phase;
/* Experimental serialized frame adapter. The registry must outlive every
 * frame, including idle frames. All registry and frame calls must share
 * external serialization. A frame owns one opaque ledger lease while live.
 * No executable mappings or actual scheduler callbacks are owned here.
 * Finish/cancel_complete are called only after all execution and cleanup
 * using the pinned generation have stopped. Not a cancellation request. */
atto_frame *atto_frame_create(atto_generation_registry *registry);
atto_gen_status atto_frame_destroy(atto_frame *frame);
atto_gen_status atto_frame_begin(atto_frame *frame, uint64_t *generation);
atto_gen_status atto_frame_suspend(atto_frame *frame);
atto_gen_status atto_frame_resume(atto_frame *frame, uint64_t *generation);
atto_gen_status atto_frame_finish(atto_frame *frame);
atto_gen_status atto_frame_cancel_complete(atto_frame *frame);
atto_gen_status atto_frame_snapshot(const atto_frame *frame, atto_frame_phase *phase, uint64_t *generation);
#ifdef __cplusplus
}
#endif
#endif
