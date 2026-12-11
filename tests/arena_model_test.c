#include "atto_arena.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)

int main(void)
{
    unsigned long cases = 0;
    for (size_t cap = 1; cap <= 32; ++cap)
        for (size_t used = 0; used <= cap; ++used)
            for (size_t size = 1; size <= cap + 1; ++size)
                for (size_t align = 1; align <= 64; align *= 2) {
                    atto_arena *a = atto_arena_create(cap);
                    size_t off = 999;
                    CHECK(a);
                    if (used)
                        CHECK(atto_arena_alloc(a, used, 1, &off) == ATTO_ARENA_OK && off == 0);
                    off = 999;
                    size_t expected = ((used + align - 1) / align) * align;
                    atto_arena_status s = atto_arena_alloc(a, size, align, &off);
                    if (expected + size <= cap) {
                        CHECK(s == ATTO_ARENA_OK && off == expected);
                        CHECK(atto_arena_used(a) == expected + size);
                    } else {
                        CHECK(s == ATTO_ARENA_LIMIT && off == 999);
                        CHECK(atto_arena_used(a) == used);
                    }
                    atto_arena_destroy(a);
                    ++cases;
                }
    printf("bounded arena model: %lu cases passed\n", cases);
    return EXIT_SUCCESS;
}
