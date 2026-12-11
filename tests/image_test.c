#include "atto_generation.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return EXIT_FAILURE; } } while (0)

/* Only load the test-built, trusted modules supplied by CMake. */
static int apply(void *image, int value)
{
    void *symbol = dlsym(image, "atto_fixture_step");
    if (!symbol) abort();
    int (*step)(int);
    _Static_assert(sizeof(step) == sizeof(symbol), "POSIX function pointer size");
    memcpy(&step, &symbol, sizeof(step));
    return step(value);
}

int main(int argc, char **argv)
{
    CHECK(argc == 3);
    void *v1 = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    void *v2 = dlopen(argv[2], RTLD_NOW | RTLD_LOCAL);
    CHECK(v1 && v2 && v1 != v2);
    atto_generation_registry *r = atto_gen_create();
    CHECK(r);
    uint64_t a, b, id = 999;
    atto_gen_lease old, next, rejected;
    void *image = NULL;
    CHECK(atto_gen_stage_image(r, v1, &a) == ATTO_GEN_OK);
    CHECK(atto_gen_stage_image(r, v1, &id) == ATTO_GEN_INVALID && id == 999);
    CHECK(atto_gen_stage_image(r, v2, &b) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, a, 0) == ATTO_GEN_OK);
    CHECK(atto_gen_acquire(r, &old, &id) == ATTO_GEN_OK && id == a);
    CHECK(atto_gen_image_for_lease(r, old, &image) == ATTO_GEN_OK && image == v1);
    int state = apply(image, 42);
    CHECK(state == 43);
    CHECK(atto_gen_publish(r, b, 1) == ATTO_GEN_OK);
    CHECK(atto_gen_acquire(r, &next, &id) == ATTO_GEN_OK && id == b);
    CHECK(atto_gen_image_for_lease(r, next, &image) == ATTO_GEN_OK && image == v2);
    state = apply(image, state);
    CHECK(state == 53);
    CHECK(atto_gen_publish(r, a, 2) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, b) == ATTO_GEN_OK);
    CHECK(atto_gen_pin(r, b, &rejected) == ATTO_GEN_INVALID);
    image = NULL;
    CHECK(atto_gen_collect_image(r, b, &image) == ATTO_GEN_BUSY && !image);
    CHECK(atto_gen_image_for_lease(r, next, &image) == ATTO_GEN_OK && apply(image, 0) == 10);
    CHECK(atto_gen_release(r, next) == ATTO_GEN_OK);
    image = NULL;
    CHECK(atto_gen_image_for_lease(r, next, &image) == ATTO_GEN_STALE && !image);
    CHECK(atto_gen_collect(r, b) == ATTO_GEN_INVALID);
    CHECK(atto_gen_collect_image(r, b, &image) == ATTO_GEN_OK && image == v2);
    CHECK(dlclose(image) == 0);
    image = NULL;
    CHECK(atto_gen_collect_image(r, b, &image) == ATTO_GEN_INVALID && !image);
    CHECK(atto_gen_image_for_lease(r, old, &image) == ATTO_GEN_OK && image == v1);
    state = apply(image, state);
    CHECK(state == 54);
    CHECK(atto_gen_clear(r, 3) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, a) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(r, a, &image) == ATTO_GEN_BUSY);
    CHECK(atto_gen_release(r, old) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(r, a, &image) == ATTO_GEN_OK && image == v1);
    CHECK(dlclose(image) == 0);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
    puts("trusted POSIX modules: 42 -> 43 -> 53 -> 54; lease-gated unload passed");
    return EXIT_SUCCESS;
}
