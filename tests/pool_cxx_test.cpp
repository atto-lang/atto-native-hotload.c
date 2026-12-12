#include "atto_frame_pool.hpp"
#include "pool_cxx_fixture.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <thread>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); std::abort(); } } while (0)
struct image {
    void* handle;
    atto_pool_step_fn guest, normal;
    atto::cleanup_fn cleanup;
};
static unsigned disposed;
template<class F> static F symbol(void* handle, const char* name) {
    (void)dlerror(); void* sym = dlsym(handle,name);
    CHECK(!dlerror() && sym && sizeof(F)==sizeof(sym));
    F result; std::memcpy(&result,&sym,sizeof result); return result;
}
static image* load(const char* path) {
    void* handle=dlopen(path,RTLD_NOW|RTLD_LOCAL); CHECK(handle);
    return new image{handle,symbol<atto_pool_step_fn>(handle,"atto_test_throw"),
        symbol<atto_pool_step_fn>(handle,"atto_test_normal"),
        symbol<atto::cleanup_fn>(handle,"atto_test_cleanup")};
}
static int unload(void* raw) {
    auto* i=static_cast<image*>(raw);
    CHECK(dlclose(i->handle)==0); delete i; ++disposed; return 0;
}
static atto_step_outcome run_guest(void* raw,void* state) {
    return static_cast<image*>(raw)->guest(raw,state);
}
static bool cleanup(void* raw,void* state) {
    return static_cast<image*>(raw)->cleanup(raw,state);
}
static atto_step_outcome run_normal(void* raw,void* state) {
    return static_cast<image*>(raw)->normal(raw,state);
}
static atto_step_outcome retry_cleanup(void* raw,void* state) {
    return cleanup(raw,state) ? ATTO_STEP_ABORT_CLEANED : ATTO_STEP_RETAIN;
}
int main(int argc,char** argv) {
    CHECK(argc==3); auto* pool=atto_pool_create(); CHECK(pool);
    atto_frame_handle a,b; CHECK(atto_pool_open(pool,&a)==ATTO_GEN_OK && atto_pool_open(pool,&b)==ATTO_GEN_OK);
    uint64_t old,next,epoch=0;
    CHECK(atto_pool_stage_owned(pool,load(argv[1]),unload,&old)==ATTO_GEN_OK);
    CHECK(atto_pool_publish(pool,old,epoch++)==ATTO_GEN_OK);
    for(unsigned n=0;n<64;++n) {
        atto_frame_state x,y; CHECK(atto_pool_begin(pool,a,&x)==ATTO_GEN_OK && x.generation==old);
        fixture_state state; state.cleanup_fails=(n%2)!=0;
        atto::cxx_step_result result; atto_gen_status status=ATTO_GEN_INVALID;
        std::thread t([&]{status=atto::step_owned_cxx(pool,a,x.token,run_guest,cleanup,&state,&result);});
        while(state.entered.load()!=1) std::this_thread::yield();
        CHECK(atto_pool_stage_owned(pool,load(argv[1+(n%2==0)]),unload,&next)==ATTO_GEN_OK);
        CHECK(atto_pool_publish(pool,next,epoch++)==ATTO_GEN_OK);
        CHECK(atto_pool_retire(pool,old)==ATTO_GEN_OK);
        CHECK(atto_pool_begin(pool,b,&y)==ATTO_GEN_OK && y.generation==next);
        fixture_state fresh; atto::cxx_step_result fresh_result;
        CHECK(atto::step_owned_cxx(pool,b,y.token,run_normal,nullptr,&fresh,&fresh_result)==ATTO_GEN_OK);
        CHECK(fresh.delta==(n%2?1:10) && fresh_result.step.outcome==ATTO_STEP_FINISH);
        for(int stage=1;stage<=3;++stage) {
            while(state.entered.load()!=stage) std::this_thread::yield();
            CHECK(atto_pool_collect(pool,old)==ATTO_GEN_BUSY && disposed==n);
            CHECK(atto_pool_cancel_complete(pool,a,x.token)==ATTO_GEN_BUSY);
            CHECK(atto_pool_request_cancel(pool,a,x.token)==ATTO_GEN_OK);
            state.proceed.store(stage);
        }
        t.join(); CHECK(status==ATTO_GEN_OK);
        CHECK(state.delta==(n%2?10:1) && state.stack_drops==1 && state.exception_drops==1 && state.cleanups==1);
        if(state.cleanup_fails) {
            CHECK(result.failure==atto::step_failure::cleanup_pending && result.step.outcome==ATTO_STEP_RETAIN);
            CHECK(atto_pool_collect(pool,old)==ATTO_GEN_BUSY);
            state.cleanup_fails=false;
            CHECK(atto::step_owned_cxx(pool,a,x.token,retry_cleanup,nullptr,&state,&result)==ATTO_GEN_OK);
            CHECK(result.step.outcome==ATTO_STEP_ABORT_CLEANED && state.cleanups==2);
        } else {
            CHECK(result.failure==atto::step_failure::cleaned && result.step.outcome==ATTO_STEP_ABORT_CLEANED);
        }
        CHECK(atto_pool_collect(pool,old)==ATTO_GEN_OK && disposed==n+1);
        old=next;
    }
    CHECK(atto_pool_close(pool,a)==ATTO_GEN_OK && atto_pool_close(pool,b)==ATTO_GEN_OK);
    CHECK(atto_pool_clear(pool,epoch)==ATTO_GEN_OK && atto_pool_retire(pool,old)==ATTO_GEN_OK);
    CHECK(atto_pool_collect(pool,old)==ATTO_GEN_OK && disposed==65);
    CHECK(atto_pool_destroy(pool)==ATTO_GEN_OK);
    std::puts("C++ unwind: 64 cutovers, 128 guest calls, 96 cleanups, 65 disposals PASS");
}
