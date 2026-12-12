#include "atto_generation.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <stdbool.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); abort(); } } while (0)
enum { ROUNDS = 10000, READERS = 4, WRITERS = 2 };
static atto_generation_registry *registry;
static uint64_t ids[2];
static int images[2];
static atomic_bool start = false;

static void wait_start(void)
{
    while (!atomic_load_explicit(&start, memory_order_acquire)) { }
}

static void *reader(void *unused)
{
    (void)unused;
    wait_start();
    for (unsigned i = 0; i < ROUNDS; ++i) {
        atto_gen_lease lease;
        uint64_t id;
        void *image = NULL;
        CHECK(atto_gen_acquire(registry, &lease, &id) == ATTO_GEN_OK);
        CHECK(id == ids[0] || id == ids[1]);
        CHECK(atto_gen_image_for_lease(registry, lease, &image) == ATTO_GEN_OK);
        CHECK(image == &images[id == ids[1]]);
        CHECK(atto_gen_release(registry, lease) == ATTO_GEN_OK);
        CHECK(atto_gen_release(registry, lease) == ATTO_GEN_STALE);
    }
    return NULL;
}

static void *writer(void *unused)
{
    (void)unused;
    wait_start();
    for (unsigned i = 0; i < ROUNDS; ++i) {
        atto_gen_status result;
        do {
            uint64_t current, epoch;
            CHECK(atto_gen_current(registry, &current, &epoch) == ATTO_GEN_OK);
            CHECK(current == ids[0] || current == ids[1]);
            result = atto_gen_publish(registry, ids[current == ids[0]], epoch);
            CHECK(result == ATTO_GEN_OK || result == ATTO_GEN_STALE);
        } while (result == ATTO_GEN_STALE);
    }
    return NULL;
}

int main(void)
{
    registry = atto_gen_create();
    CHECK(registry);
    CHECK(atto_gen_stage_image(registry, &images[0], &ids[0]) == ATTO_GEN_OK);
    CHECK(atto_gen_stage_image(registry, &images[1], &ids[1]) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(registry, ids[0], 0) == ATTO_GEN_OK);
    pthread_t readers[READERS], writers[WRITERS];
    for (unsigned i = 0; i < READERS; ++i) CHECK(pthread_create(&readers[i], NULL, reader, NULL) == 0);
    for (unsigned i = 0; i < WRITERS; ++i) CHECK(pthread_create(&writers[i], NULL, writer, NULL) == 0);
    atomic_store_explicit(&start, true, memory_order_release);
    for (unsigned i = 0; i < READERS; ++i) CHECK(pthread_join(readers[i], NULL) == 0);
    for (unsigned i = 0; i < WRITERS; ++i) CHECK(pthread_join(writers[i], NULL) == 0);
    uint64_t id, epoch;
    CHECK(atto_gen_current(registry, &id, &epoch) == ATTO_GEN_OK);
    CHECK(epoch == 1 + WRITERS * ROUNDS && id == ids[0]);
    atto_gen_lease lease;
    CHECK(atto_gen_acquire(registry, &lease, &id) == ATTO_GEN_OK);
    CHECK(atto_gen_clear(registry, epoch) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(registry, ids[0]) == ATTO_GEN_OK);
    void *image = NULL;
    CHECK(atto_gen_collect_image(registry, ids[0], &image) == ATTO_GEN_BUSY && image == NULL);
    CHECK(atto_gen_release(registry, lease) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(registry, ids[0], &image) == ATTO_GEN_OK && image == &images[0]);
    CHECK(atto_gen_retire(registry, ids[1]) == ATTO_GEN_OK);
    CHECK(atto_gen_collect_image(registry, ids[1], &image) == ATTO_GEN_OK && image == &images[1]);
    CHECK(atto_gen_destroy(registry) == ATTO_GEN_OK);
    puts("registry concurrency: 40000 reader leases, 20000 publications passed");
    return EXIT_SUCCESS;
}
