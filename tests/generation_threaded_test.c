#include "atto_generation.h"
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); exit(EXIT_FAILURE); } } while (0)
enum { WORKERS = 4, ROUNDS = 256 };
typedef struct { unsigned value; unsigned *disposed; } resource;
typedef struct {
    atto_generation_registry *registry;
    pthread_mutex_t gate;
    atomic_uint phase, pinned, derived, released;
} fixture;
static resource *make_resource(unsigned value, unsigned *disposed)
{
    resource *p = malloc(sizeof *p);
    CHECK(p);
    *p = (resource){value, disposed};
    return p;
}
static int dispose(void *ptr)
{
    resource *p = ptr;
    ++*p->disposed;
    free(p);
    return 0;
}
static void await_count(atomic_uint *count, unsigned expected)
{
    while (atomic_load(count) < expected) sched_yield();
}
static void lock(fixture *f) { CHECK(!pthread_mutex_lock(&f->gate)); }
static void unlock(fixture *f) { CHECK(!pthread_mutex_unlock(&f->gate)); }
static void *worker(void *arg)
{
    fixture *f = arg;
    for (unsigned round = 0; round < ROUNDS; ++round) {
        atto_gen_lease parent, child;
        uint64_t generation, actual;
        void *out = NULL;
        await_count(&f->phase, 3 * round + 1);
        lock(f);
        CHECK(atto_gen_acquire(f->registry, &parent, &generation) == ATTO_GEN_OK);
        unlock(f);
        atomic_fetch_add(&f->pinned, 1);
        await_count(&f->phase, 3 * round + 2);
        lock(f);
        CHECK(atto_gen_retain(f->registry, parent, &child, &actual) == ATTO_GEN_OK && actual == generation);
        CHECK(atto_gen_release(f->registry, parent) == ATTO_GEN_OK);
        CHECK(atto_gen_owned_resource(f->registry, child, &out) == ATTO_GEN_OK);
        unlock(f);
        atomic_fetch_add(&f->derived, 1);
        /* Real concurrent read outside the ledger gate, protected by the child lease. */
        CHECK(((resource *)out)->value == round);
        await_count(&f->phase, 3 * round + 3);
        CHECK(((resource *)out)->value == round);
        lock(f);
        CHECK(atto_gen_release(f->registry, child) == ATTO_GEN_OK);
        CHECK(atto_gen_release(f->registry, parent) == ATTO_GEN_STALE);
        unlock(f);
        atomic_fetch_add(&f->released, 1);
    }
    return NULL;
}
int main(void)
{
    fixture f = {.registry = atto_gen_create()};
    CHECK(f.registry);
    CHECK(!pthread_mutex_init(&f.gate, NULL));
    atomic_init(&f.phase, 0);
    atomic_init(&f.pinned, 0);
    atomic_init(&f.derived, 0);
    atomic_init(&f.released, 0);
    pthread_t threads[WORKERS];
    unsigned disposed = 0;
    uint64_t old, next, epoch = 0;
    CHECK(atto_gen_stage_owned(f.registry, make_resource(0, &disposed), dispose, &old) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(f.registry, old, epoch++) == ATTO_GEN_OK);
    for (unsigned i = 0; i < WORKERS; ++i) CHECK(!pthread_create(&threads[i], NULL, worker, &f));
    for (unsigned round = 0; round < ROUNDS; ++round) {
        unsigned expected = WORKERS * (round + 1);
        atomic_store(&f.phase, 3 * round + 1);
        await_count(&f.pinned, expected);
        lock(&f);
        CHECK(atto_gen_stage_owned(f.registry, make_resource(round + 1, &disposed), dispose, &next) == ATTO_GEN_OK);
        CHECK(atto_gen_publish(f.registry, next, epoch++) == ATTO_GEN_OK);
        CHECK(atto_gen_retire(f.registry, old) == ATTO_GEN_OK);
        CHECK(atto_gen_collect(f.registry, old) == ATTO_GEN_BUSY && disposed == round);
        unlock(&f);
        atomic_store(&f.phase, 3 * round + 2);
        await_count(&f.derived, expected);
        lock(&f);
        CHECK(atto_gen_collect(f.registry, old) == ATTO_GEN_BUSY && disposed == round);
        unlock(&f);
        atomic_store(&f.phase, 3 * round + 3);
        await_count(&f.released, expected);
        lock(&f);
        CHECK(atto_gen_collect(f.registry, old) == ATTO_GEN_OK && disposed == round + 1);
        unlock(&f);
        old = next;
    }
    for (unsigned i = 0; i < WORKERS; ++i) CHECK(!pthread_join(threads[i], NULL));
    CHECK(atto_gen_clear(f.registry, epoch) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(f.registry, old) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(f.registry, old) == ATTO_GEN_OK && disposed == ROUNDS + 1);
    CHECK(atto_gen_destroy(f.registry) == ATTO_GEN_OK);
    CHECK(!pthread_mutex_destroy(&f.gate));
    puts("256 threaded cutovers, 1024 independently retained worker leases, 257 disposals passed");
    return EXIT_SUCCESS;
}
