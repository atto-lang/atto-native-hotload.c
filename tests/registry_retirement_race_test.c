#include "atto_generation.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); abort(); } } while (0)

typedef struct {
    atto_generation_registry *r;
    uint64_t id;
    int image;
    atomic_bool start;
    atto_gen_lease lease;
    atto_gen_status pin, collect;
    void *returned;
} trial;

static void *admit(void *arg)
{
    trial *t = arg;
    while (!atomic_load_explicit(&t->start, memory_order_acquire)) { }
    t->pin = atto_gen_pin(t->r, t->id, &t->lease);
    return NULL;
}

static void *retire_collect(void *arg)
{
    trial *t = arg;
    while (!atomic_load_explicit(&t->start, memory_order_acquire)) { }
    CHECK(atto_gen_retire(t->r, t->id) == ATTO_GEN_OK);
    t->collect = atto_gen_collect_image(t->r, t->id, &t->returned);
    return NULL;
}

static void run(unsigned mode)
{
    trial t = {0};
    atomic_init(&t.start, mode != 0);
    t.r = atto_gen_create();
    CHECK(t.r && atto_gen_stage_image(t.r, &t.image, &t.id) == ATTO_GEN_OK);
    if (mode == 1) { admit(&t); retire_collect(&t); }
    else if (mode == 2) { retire_collect(&t); admit(&t); }
    else {
        pthread_t a, b;
        CHECK(pthread_create(&a, NULL, admit, &t) == 0);
        CHECK(pthread_create(&b, NULL, retire_collect, &t) == 0);
        atomic_store_explicit(&t.start, true, memory_order_release);
        CHECK(pthread_join(a, NULL) == 0);
        CHECK(pthread_join(b, NULL) == 0);
    }
    if (mode == 1) CHECK(t.pin == ATTO_GEN_OK);
    if (mode == 2) CHECK(t.pin == ATTO_GEN_INVALID);
    if (t.pin == ATTO_GEN_OK) {
        void *image = NULL;
        CHECK(t.collect == ATTO_GEN_BUSY && !t.returned);
        CHECK(atto_gen_image_for_lease(t.r, t.lease, &image) == ATTO_GEN_OK && image == &t.image);
        CHECK(atto_gen_release(t.r, t.lease) == ATTO_GEN_OK);
        CHECK(atto_gen_collect_image(t.r, t.id, &t.returned) == ATTO_GEN_OK);
    } else {
        CHECK(t.pin == ATTO_GEN_INVALID && t.collect == ATTO_GEN_OK);
        CHECK(!t.lease.owner && !t.lease.ticket);
    }
    CHECK(t.returned == &t.image);
    CHECK(atto_gen_collect_image(t.r, t.id, &t.returned) == ATTO_GEN_INVALID);
    CHECK(atto_gen_destroy(t.r) == ATTO_GEN_OK);
}

int main(void)
{
    run(1);
    run(2);
    for (unsigned i = 0; i < 500; ++i) run(0);
    puts("registry retirement: 500 concurrent admission/retire races, 2 ordered controls passed");
    return EXIT_SUCCESS;
}
