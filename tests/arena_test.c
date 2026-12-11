#include "atto_arena.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)

int main(void)
{
    CHECK(!atto_arena_create(0));
    atto_arena *a = atto_arena_create(32);
    CHECK(a);
    size_t off = 99;
    uint8_t bytes[32] = {0}, value = 42, observed = 0;
    CHECK(atto_arena_read(a, 0, bytes, 1) == ATTO_ARENA_INVALID);
    CHECK(atto_arena_alloc(a, 3, 1, &off) == ATTO_ARENA_OK && off == 0);
    CHECK(atto_arena_alloc(a, 8, 8, &off) == ATTO_ARENA_OK && off == 8);
    CHECK(atto_arena_used(a) == 16);
    CHECK(atto_arena_read(a, 0, bytes, 16) == ATTO_ARENA_OK);
    for (size_t i = 0; i < 16; ++i) CHECK(bytes[i] == 0);
    CHECK(atto_arena_write(a, 8, &value, 1) == ATTO_ARENA_OK);
    CHECK(atto_arena_alloc(a, 1, 3, &off) == ATTO_ARENA_INVALID);
    CHECK(atto_arena_alloc(a, SIZE_MAX, 8, &off) == ATTO_ARENA_LIMIT);
    CHECK(atto_arena_alloc(a, 1, SIZE_MAX / 2 + 1, &off) == ATTO_ARENA_LIMIT);
    CHECK(off == 8 && atto_arena_used(a) == 16);
    CHECK(atto_arena_write(a, SIZE_MAX, &value, 1) == ATTO_ARENA_INVALID);
    CHECK(atto_arena_read(a, 8, bytes, SIZE_MAX) == ATTO_ARENA_INVALID);
    CHECK(atto_arena_read(a, 16, bytes, 0) == ATTO_ARENA_INVALID);
    atto_arena *b = atto_arena_clone(a);
    CHECK(b && atto_arena_used(b) == 16);
    CHECK(atto_arena_read(b, 8, &observed, 1) == ATTO_ARENA_OK && observed == 42);
    value = 77;
    CHECK(atto_arena_write(b, 8, &value, 1) == ATTO_ARENA_OK);
    CHECK(atto_arena_read(a, 8, &observed, 1) == ATTO_ARENA_OK && observed == 42);
    CHECK(atto_arena_alloc(b, 16, 16, &off) == ATTO_ARENA_OK && off == 16);
    CHECK(atto_arena_alloc(b, 1, 1, &off) == ATTO_ARENA_LIMIT);
    CHECK(atto_arena_used(a) == 16);
    atto_arena_destroy(a);
    CHECK(atto_arena_read(b, 8, &observed, 1) == ATTO_ARENA_OK && observed == 77);
    atto_arena_destroy(b);
    atto_arena_destroy(NULL);
    puts("arena allocation and independent clone checks passed");
    return EXIT_SUCCESS;
}
