#include "atto_arena.h"
#include <stdlib.h>
#include <string.h>

struct atto_arena {
    size_t capacity, used;
    unsigned char *bytes;
};

atto_arena *atto_arena_create(size_t capacity)
{
    if (!capacity) return NULL;
    atto_arena *a = malloc(sizeof(*a));
    if (!a) return NULL;
    a->bytes = calloc(capacity, 1);
    if (!a->bytes) { free(a); return NULL; }
    a->capacity = capacity;
    a->used = 0;
    return a;
}

void atto_arena_destroy(atto_arena *a)
{
    if (!a) return;
    free(a->bytes);
    free(a);
}

atto_arena *atto_arena_clone(const atto_arena *a)
{
    if (!a) return NULL;
    atto_arena *b = atto_arena_create(a->capacity);
    if (!b) return NULL;
    memcpy(b->bytes, a->bytes, a->used);
    b->used = a->used;
    return b;
}

size_t atto_arena_used(const atto_arena *a)
{
    return a ? a->used : 0;
}

atto_arena_status atto_arena_alloc(atto_arena *a, size_t size,
                                  size_t alignment, size_t *offset)
{
    if (!a || !offset || !size || !alignment ||
        (alignment & (alignment - 1))) return ATTO_ARENA_INVALID;
    size_t remainder = a->used & (alignment - 1);
    size_t padding = remainder ? alignment - remainder : 0;
    size_t remaining = a->capacity - a->used;
    if (padding > remaining || size > remaining - padding)
        return ATTO_ARENA_LIMIT;
    *offset = a->used + padding;
    a->used = *offset + size;
    return ATTO_ARENA_OK;
}

static int valid(const atto_arena *a, size_t offset, size_t size)
{
    return a && size && offset <= a->used && size <= a->used - offset;
}

atto_arena_status atto_arena_read(const atto_arena *a, size_t offset,
                                 void *dst, size_t size)
{
    if (!dst || !valid(a, offset, size)) return ATTO_ARENA_INVALID;
    memcpy(dst, a->bytes + offset, size);
    return ATTO_ARENA_OK;
}

atto_arena_status atto_arena_write(atto_arena *a, size_t offset,
                                  const void *src, size_t size)
{
    if (!src || !valid(a, offset, size)) return ATTO_ARENA_INVALID;
    memcpy(a->bytes + offset, src, size);
    return ATTO_ARENA_OK;
}
