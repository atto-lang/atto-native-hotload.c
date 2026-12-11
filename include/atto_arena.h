#ifndef ATTO_ARENA_H
#define ATTO_ARENA_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct atto_arena atto_arena;
typedef enum {
    ATTO_ARENA_OK = 0, ATTO_ARENA_INVALID, ATTO_ARENA_LIMIT
} atto_arena_status;

/* Fixed-capacity byte arena. Caller serializes every operation and owns
 * lifetime. Offsets are logical byte offsets, not native pointers or
 * capabilities. All allocated bytes and alignment padding start zeroed.
 * Read/write address the initialized prefix, including padding.
 * Zero-length operations are rejected. No individual free or reset. */
atto_arena *atto_arena_create(size_t capacity);
void atto_arena_destroy(atto_arena *arena);
atto_arena *atto_arena_clone(const atto_arena *arena);
size_t atto_arena_used(const atto_arena *arena);
atto_arena_status atto_arena_alloc(atto_arena *arena, size_t size,
                                  size_t alignment, size_t *offset);
atto_arena_status atto_arena_read(const atto_arena *arena, size_t offset,
                                 void *dst, size_t size);
atto_arena_status atto_arena_write(atto_arena *arena, size_t offset,
                                  const void *src, size_t size);
#ifdef __cplusplus
}
#endif
#endif
