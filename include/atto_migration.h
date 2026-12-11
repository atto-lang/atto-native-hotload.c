#ifndef ATTO_MIGRATION_H
#define ATTO_MIGRATION_H
#include <stddef.h>
#include <stdint.h>
#include "atto_arena.h"
#include "atto_generation.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct atto_actor_cell atto_actor_cell;
typedef enum {
    ATTO_MIG_OK = 0, ATTO_MIG_INVALID, ATTO_MIG_BUSY,
    ATTO_MIG_STALE, ATTO_MIG_LIMIT, ATTO_MIG_FAILED
} atto_mig_status;
typedef struct {
    const atto_actor_cell *owner;
    uint64_t serial;
} atto_mig_ticket;

/* Prototype: externally serialized, quiescent actor cell. The cell clones
 * initial state and owns both arenas. Generation/schema IDs are trusted host
 * metadata; registry-bound cells own generation leases. Tickets are scoped to a live cell. Failed candidate operations require abort.
 * All calls, including reads, require the same external serialization.
 * The scheduler must drain all execution and callbacks before prepare. */
atto_actor_cell *atto_cell_create(uint64_t generation, uint64_t schema,
                                 const atto_arena *initial);
/* Registry-bound variant. Owns a live pin and, during prepare, a second
 * candidate pin. Externally serialize the cell and its callbacks.
 * Registry must outlive cell. Retirement forbids fresh admission but a
 * previously admitted candidate can still commit. Pins protect registered image ownership. */
atto_actor_cell *atto_cell_create_pinned(atto_generation_registry *registry,
                                        uint64_t generation, uint64_t schema,
                                        const atto_arena *initial);
/* Synchronous trusted host callback. Image borrow is valid only until return.
 * Callback may use cell read/write/snapshot but cannot prepare, destroy or
 * recursively dispatch this cell. No suspension, escaping image pointers,
 * nonlocal exits, or rollback of callback writes. Caller serializes the cell.
 * expected_schema is a host assertion, not image authentication. */
typedef atto_mig_status (*atto_dispatch_fn)(void *image, atto_actor_cell *cell, void *context);
atto_mig_status atto_cell_dispatch(atto_actor_cell *cell, uint64_t expected_schema,
                                   atto_dispatch_fn callback, void *context);
atto_mig_status atto_cell_destroy(atto_actor_cell *cell);
atto_mig_status atto_cell_snapshot(const atto_actor_cell *cell,
                                   uint64_t *generation, uint64_t *schema,
                                   uint64_t *revision);
atto_mig_status atto_cell_read(const atto_actor_cell *cell, size_t offset,
                               void *dst, size_t size);
atto_mig_status atto_cell_write(atto_actor_cell *cell, size_t offset,
                                const void *src, size_t size);
atto_mig_status atto_mig_prepare(atto_actor_cell *cell, uint64_t expected_revision,
                                 uint64_t generation, uint64_t schema,
                                 atto_mig_ticket *ticket);
atto_mig_status atto_mig_write(atto_actor_cell *cell, atto_mig_ticket ticket,
                               size_t offset, const void *src, size_t size);
atto_mig_status atto_mig_alloc(atto_actor_cell *cell, atto_mig_ticket ticket,
                               size_t size, size_t alignment, size_t *offset);
atto_mig_status atto_mig_commit(atto_actor_cell *cell, atto_mig_ticket ticket);
atto_mig_status atto_mig_abort(atto_actor_cell *cell, atto_mig_ticket ticket);
#ifdef __cplusplus
}
#endif
#endif
