// Linux host-only test. Only load the trusted fixture built by run.mjs.
#define _GNU_SOURCE
#include "atto_generation.h"
#include "atto_image_admission.h"
#include <arpa/inet.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <openssl/evp.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d failed: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

struct ticket { EVP_PKEY *key; unsigned char signature[64]; };
static int authenticate(const uint8_t *image, size_t size, void *context)
{
    struct ticket *t = context;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    int ok = ctx && EVP_DigestVerifyInit(ctx, NULL, NULL, NULL, t->key) == 1 &&
        EVP_DigestVerify(ctx, t->signature, sizeof t->signature, image, size) == 1;
    EVP_MD_CTX_free(ctx);
    return ok;
}

static void *load_snapshot(const atto_admitted_bytes *image)
{
    int fd = memfd_create("fabric-test", MFD_CLOEXEC | MFD_ALLOW_SEALING);
    CHECK(fd >= 0);
    size_t length = atto_admitted_size(image);
    CHECK(write(fd, atto_admitted_data(image), length) == (ssize_t)length);
    CHECK(fcntl(fd, F_ADD_SEALS, F_SEAL_WRITE | F_SEAL_SHRINK |
                F_SEAL_GROW | F_SEAL_SEAL) == 0);
    char path[64];
    snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!handle) fprintf(stderr, "%s\n", dlerror());
    CHECK(handle && close(fd) == 0);
    return handle;
}

static unsigned disposals;
static int dispose(void *handle)
{
    CHECK(dlclose(handle) == 0);
    ++disposals;
    return 0;
}

static void exercise(atto_admitted_bytes *image)
{
    const atto_image_descriptor_v1 expected = {
        ATTO_IMAGE_MAGIC_V1, ATTO_IMAGE_ABI_V1, 1, 11, 22, 0, 33
    };
    atto_generation_registry *r = atto_gen_create_checked_v1(&expected);
    CHECK(r);
    void *handle = load_snapshot(image);
    const atto_image_descriptor_v1 *desc = dlsym(handle, "fixture_descriptor");
    CHECK(desc);
    uint64_t id, active;
    atto_gen_lease lease;
    atto_image_descriptor_v1 wrong = *desc;
    wrong.protocol_id++;
    CHECK(atto_gen_stage_checked_owned_v1(r, handle, dispose, &wrong, &id) != ATTO_GEN_OK);
    CHECK(atto_gen_stage_checked_owned_v1(r, handle, dispose, desc, &id) == ATTO_GEN_OK);
    CHECK(atto_gen_publish(r, id, 1) == ATTO_GEN_STALE);
    CHECK(atto_gen_acquire(r, &lease, &active) == ATTO_GEN_INVALID);
    CHECK(atto_gen_publish(r, id, 0) == ATTO_GEN_OK);
    CHECK(atto_gen_acquire(r, &lease, &active) == ATTO_GEN_OK && active == id);
    void *leased = NULL;
    CHECK(atto_gen_owned_resource(r, lease, &leased) == ATTO_GEN_OK && leased == handle);
    CHECK(atto_gen_clear(r, 1) == ATTO_GEN_OK);
    CHECK(atto_gen_retire(r, id) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, id) == ATTO_GEN_BUSY && !disposals);
    // Finish the already leased turn while new admission is closed.
    uint64_t (*increment)(uint64_t) = (uint64_t (*)(uint64_t))dlsym(leased, "increment");
    CHECK(increment && increment(41) == 42);
    CHECK(atto_gen_release(r, lease) == ATTO_GEN_OK);
    CHECK(atto_gen_collect(r, id) == ATTO_GEN_OK && disposals == 1);
    CHECK(atto_gen_destroy(r) == ATTO_GEN_OK);
}

int main(void)
{
    unsigned char key[32];
    CHECK(fread(key, 1, sizeof key, stdin) == sizeof key);
    struct ticket t = { .key = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,
                                                          NULL, key, sizeof key) };
    CHECK(t.key);
    printf("ready %ld\n", (long)getpid());
    fflush(stdout);
    for (;;) {
        uint32_t wire;
        CHECK(fread(&wire, sizeof wire, 1, stdin) == 1);
        size_t length = ntohl(wire);
        const size_t limit = 1024 * 1024;
        CHECK(length && length <= limit);
        CHECK(fread(t.signature, 1, 64, stdin) == 64);
        uint8_t *source = malloc(length);
        CHECK(source && fread(source, 1, length, stdin) == length);
        atto_admitted_bytes *snapshot = NULL;
        atto_admit_status status = atto_image_admit(source, length, limit,
                                                    authenticate, &t, &snapshot);
        free(source);
        if (status == ATTO_ADMIT_DENIED) {
            CHECK(!snapshot);
            puts("denied");
            fflush(stdout);
            continue;
        }
        CHECK(status == ATTO_ADMIT_OK);
        exercise(snapshot);
        atto_admitted_free(snapshot);
        printf("retired %ld\n", (long)getpid());
        break;
    }
    EVP_PKEY_free(t.key);
    return 0;
}
