#include "atto_frame_pool.h"
#include "atto_generation_internal.h"
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
typedef SRWLOCK pool_mutex;
static int init(pool_mutex *m) { InitializeSRWLock(m); return 1; }
static void lock(pool_mutex *m) { AcquireSRWLockExclusive(m); }
static void unlock(pool_mutex *m) { ReleaseSRWLockExclusive(m); }
static void dispose(pool_mutex *m) { (void)m; }
#else
#include <pthread.h>
typedef pthread_mutex_t pool_mutex;
static int init(pool_mutex *m) { return pthread_mutex_init(m, NULL) == 0; }
static void lock(pool_mutex *m) { if (pthread_mutex_lock(m)) abort(); }
static void unlock(pool_mutex *m) { if (pthread_mutex_unlock(m)) abort(); }
static void dispose(pool_mutex *m) { if (pthread_mutex_destroy(m)) abort(); }
#endif

enum { FRAME_CAP = 32 };
typedef struct { uint64_t id; atto_frame *frame; int executing; } slot;
struct atto_frame_pool {
    pool_mutex mutex;
    atto_generation_registry *registry;
    uint64_t last_id;
    slot slots[FRAME_CAP];
};

static atto_frame_pool *pool_create(const atto_image_descriptor_v1 *baseline, int checked)
{
    atto_frame_pool *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    if (!init(&p->mutex)) { free(p); return NULL; }
    p->registry = checked ? atto_gen_create_checked_v1(baseline) : atto_gen_create();
    if (!p->registry) { dispose(&p->mutex); free(p); return NULL; }
    return p;
}

atto_frame_pool *atto_pool_create(void)
{
    return pool_create(NULL, 0);
}

atto_frame_pool *atto_pool_create_checked_v1(const atto_image_descriptor_v1 *baseline)
{
    return pool_create(baseline, 1);
}

atto_gen_status atto_pool_destroy(atto_frame_pool *p)
{
    if (!p) return ATTO_GEN_INVALID;
    lock(&p->mutex);
    for (unsigned i = 0; i < FRAME_CAP; ++i) {
        if (p->slots[i].frame) { unlock(&p->mutex); return ATTO_GEN_BUSY; }
    }
    atto_gen_status s = atto_gen_destroy(p->registry);
    unlock(&p->mutex);
    if (s == ATTO_GEN_OK) { dispose(&p->mutex); free(p); }
    return s;
}

#define REG_CALL(expr) do { \
    if (!p) return ATTO_GEN_INVALID; \
    lock(&p->mutex); atto_gen_status s = (expr); unlock(&p->mutex); return s; \
} while (0)

atto_gen_status atto_pool_stage(atto_frame_pool *p, uint64_t *id)
{ REG_CALL(atto_gen_stage(p->registry,id)); }
atto_gen_status atto_pool_stage_owned(atto_frame_pool *p, void *resource, atto_gen_dispose_fn disposer, uint64_t *id)
{ REG_CALL(atto_gen_stage_owned(p->registry,resource,disposer,id)); }
atto_gen_status atto_pool_stage_checked_owned_v1(atto_frame_pool *p, void *resource,
    atto_gen_dispose_fn disposer, const atto_image_descriptor_v1 *descriptor, uint64_t *id)
{ REG_CALL(atto_gen_stage_checked_owned_v1(p->registry,resource,disposer,descriptor,id)); }
atto_gen_status atto_pool_publish(atto_frame_pool *p, uint64_t id, uint64_t epoch)
{ REG_CALL(atto_gen_publish(p->registry,id,epoch)); }
atto_gen_status atto_pool_clear(atto_frame_pool *p, uint64_t epoch)
{ REG_CALL(atto_gen_clear(p->registry,epoch)); }
atto_gen_status atto_pool_current(atto_frame_pool *p, uint64_t *id, uint64_t *epoch)
{ REG_CALL(atto_gen_current(p->registry,id,epoch)); }
atto_gen_status atto_pool_retire(atto_frame_pool *p, uint64_t id)
{ REG_CALL(atto_gen_retire(p->registry,id)); }
atto_gen_status atto_pool_collect(atto_frame_pool *p, uint64_t id)
{
    if (!p) return ATTO_GEN_INVALID;
    atto_disposal job;
    lock(&p->mutex);
    atto_gen_status s = atto_gen_collect_begin(p->registry, id, &job);
    unlock(&p->mutex);
    if (s != ATTO_GEN_OK) return s;
    int result = job.dispose ? job.dispose(job.resource) : 0;
    lock(&p->mutex);
    s = atto_gen_collect_end(p->registry, id, &job, result);
    unlock(&p->mutex);
    return s;
}

atto_gen_status atto_pool_open(atto_frame_pool *p, atto_frame_handle *out)
{
    if (!p || !out) return ATTO_GEN_INVALID;
    lock(&p->mutex);
    atto_gen_status s = ATTO_GEN_LIMIT;
    if (p->last_id != UINT64_MAX) {
        for (unsigned i = 0; i < FRAME_CAP; ++i) {
            slot *a = &p->slots[i];
            if (a->frame) continue;
            a->frame = atto_frame_create(p->registry);
            if (a->frame) {
                a->id = ++p->last_id;
                *out = (atto_frame_handle){p,a->id};
                s = ATTO_GEN_OK;
            }
            break;
        }
    }
    unlock(&p->mutex);
    return s;
}

/* Lookup and use are always under the same lock. No frame pointer escapes. */
static slot *find(atto_frame_pool *p, uint64_t id)
{
    for (unsigned i = 0; i < FRAME_CAP; ++i)
        if (p->slots[i].frame && p->slots[i].id == id) return &p->slots[i];
    return NULL;
}
#define FRAME_CALL(expr) do { \
    if (!p || h.owner != p || !h.id) return ATTO_GEN_INVALID; \
    lock(&p->mutex); slot *a = find(p,h.id); \
    atto_gen_status s = a ? (a->executing ? ATTO_GEN_BUSY : (expr)) : ATTO_GEN_STALE; \
    unlock(&p->mutex); return s; \
} while (0)

static atto_gen_status close_slot(slot *a)
{
    atto_gen_status s = atto_frame_destroy(a->frame);
    if (s == ATTO_GEN_OK) *a = (slot){0};
    return s;
}
atto_gen_status atto_pool_close(atto_frame_pool *p, atto_frame_handle h)
{ FRAME_CALL(close_slot(a)); }
atto_gen_status atto_pool_begin(atto_frame_pool *p, atto_frame_handle h, atto_frame_state *out)
{ FRAME_CALL(atto_frame_begin(a->frame,out)); }
atto_gen_status atto_pool_suspend(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t, atto_frame_state *out)
{ FRAME_CALL(atto_frame_suspend(a->frame,t,out)); }
atto_gen_status atto_pool_resume(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t, atto_frame_state *out)
{ FRAME_CALL(atto_frame_resume(a->frame,t,out)); }
atto_gen_status atto_pool_finish(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t)
{ FRAME_CALL(atto_frame_finish(a->frame,t)); }
/* Request and observation are the only frame operations admitted while a
 * visitor executes. They never change phase, token, frame or image lifetime. */
#define CANCEL_CALL(expr) do { \
    if (!p || h.owner != p || !h.id) return ATTO_GEN_INVALID; \
    lock(&p->mutex); slot *a = find(p,h.id); \
    atto_gen_status s = a ? (expr) : ATTO_GEN_STALE; \
    unlock(&p->mutex); return s; \
} while (0)

atto_gen_status atto_pool_request_cancel(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t)
{ CANCEL_CALL(atto_frame_request_cancel(a->frame,t)); }
atto_gen_status atto_pool_cancel_requested(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t, int *out)
{ CANCEL_CALL(atto_frame_cancel_requested(a->frame,t,out)); }
atto_gen_status atto_pool_cancel_complete(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t)
{ FRAME_CALL(atto_frame_cancel_complete(a->frame,t)); }
atto_gen_status atto_pool_snapshot(atto_frame_pool *p, atto_frame_handle h, atto_frame_phase *phase, uint64_t *generation)
{ FRAME_CALL(atto_frame_snapshot(a->frame,phase,generation)); }

static void capture_resource(void *resource, void *context)
{
    *(void **)context = resource;
}

/* On success the slot cannot disappear until its execution guard is cleared.
 * No guest pointer is used after a successful terminal settlement. */
static atto_gen_status enter_owned(atto_frame_pool *p, atto_frame_handle h,
                                   atto_frame_token t, slot **held, void **resource)
{
    if (!p || h.owner != p || !h.id) return ATTO_GEN_INVALID;
    lock(&p->mutex);
    slot *a = find(p,h.id);
    if (!a || a->executing) {
        atto_gen_status s = a ? ATTO_GEN_BUSY : ATTO_GEN_STALE;
        unlock(&p->mutex);
        return s;
    }
    atto_gen_status s = atto_frame_visit_owned(a->frame,t,capture_resource,resource);
    if (s == ATTO_GEN_OK) {
        a->executing = 1;
        *held = a;
    }
    unlock(&p->mutex);
    return s;
}

atto_gen_status atto_pool_visit_owned(atto_frame_pool *p, atto_frame_handle h, atto_frame_token t,
                                     atto_frame_visit_fn visit, void *context)
{
    if (!visit) return ATTO_GEN_INVALID;
    slot *a = NULL;
    void *resource = NULL;
    atto_gen_status s = enter_owned(p,h,t,&a,&resource);
    if (s != ATTO_GEN_OK) return s;
    visit(resource,context);
    lock(&p->mutex);
    a->executing = 0;
    unlock(&p->mutex);
    return ATTO_GEN_OK;
}

atto_gen_status atto_pool_step_owned(atto_frame_pool *p, atto_frame_handle h,
                                    atto_frame_token t, atto_pool_step_fn step,
                                    void *context, atto_pool_step_result *out)
{
    if (!step || !out) return ATTO_GEN_INVALID;
    slot *a = NULL;
    void *resource = NULL;
    atto_gen_status s = enter_owned(p,h,t,&a,&resource);
    if (s != ATTO_GEN_OK) return s;
    atto_step_outcome outcome = step(resource,context);
    atto_pool_step_result result = {.outcome=outcome};
    lock(&p->mutex);
    switch (outcome) {
    case ATTO_STEP_RETAIN: break;
    case ATTO_STEP_SUSPEND:
        s = atto_frame_suspend(a->frame,t,&result.suspended); break;
    case ATTO_STEP_FINISH:
        s = atto_frame_finish(a->frame,t); break;
    case ATTO_STEP_ABORT_CLEANED:
        s = atto_frame_cancel_complete(a->frame,t); break;
    default: s = ATTO_GEN_INVALID; break;
    }
    if (s == ATTO_GEN_OK) *out = result;
    a->executing = 0;
    unlock(&p->mutex);
    return s;
}
