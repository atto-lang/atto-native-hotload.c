use std::ffi::c_void;
use std::mem::size_of;
use std::ptr;

#[repr(C)]
struct Descriptor { magic: u64, abi: u64, fields: u64, schema: u64, protocol: u64, flags: u64, supervisor: u64 }
#[repr(C)]
#[derive(Clone, Copy)]
struct Handle { owner: *const c_void, id: u64 }
#[repr(C)]
#[derive(Clone, Copy)]
struct Token { owner: *const c_void, incarnation: u64, transition: u64 }
#[repr(C)]
#[derive(Clone, Copy)]
struct State { token: Token, generation: u64 }
type DropFn = unsafe extern "C" fn(*mut c_void) -> i32;
type VisitFn = unsafe extern "C" fn(*mut c_void, *mut c_void);
#[link(name = "atto_hotload")]
extern "C" {
    fn atto_pool_create_checked_v1(d: *const Descriptor) -> *mut c_void;
    fn atto_pool_destroy(p: *mut c_void) -> i32;
    fn atto_pool_stage_checked_owned_v1(p: *mut c_void, resource: *mut c_void, drop: DropFn, d: *const Descriptor, id: *mut u64) -> i32;
    fn atto_pool_publish(p: *mut c_void, id: u64, epoch: u64) -> i32;
    fn atto_pool_clear(p: *mut c_void, epoch: u64) -> i32;
    fn atto_pool_retire(p: *mut c_void, id: u64) -> i32;
    fn atto_pool_collect(p: *mut c_void, id: u64) -> i32;
    fn atto_pool_open(p: *mut c_void, out: *mut Handle) -> i32;
    fn atto_pool_close(p: *mut c_void, h: Handle) -> i32;
    fn atto_pool_begin(p: *mut c_void, h: Handle, out: *mut State) -> i32;
    fn atto_pool_suspend(p: *mut c_void, h: Handle, t: Token, out: *mut State) -> i32;
    fn atto_pool_resume(p: *mut c_void, h: Handle, t: Token, out: *mut State) -> i32;
    fn atto_pool_finish(p: *mut c_void, h: Handle, t: Token) -> i32;
    fn atto_pool_visit_owned(p: *mut c_void, h: Handle, t: Token, visit: VisitFn, context: *mut c_void) -> i32;
}
struct Resource { value: u64, calls: u64, pool: *mut c_void, id: u64, reentry: i32 }
unsafe extern "C" fn dispose(resource: *mut c_void) -> i32 {
    let r = &mut *resource.cast::<Resource>();
    r.reentry = atto_pool_collect(r.pool, r.id);
    r.calls += 1;
    if r.calls == 1 { 1 } else { 0 }
}
unsafe extern "C" fn visit(resource: *mut c_void, context: *mut c_void) {
    *context.cast::<u64>() = (*resource.cast::<Resource>()).value;
}
fn main() {
    assert_eq!((size_of::<usize>(), size_of::<Descriptor>(), size_of::<Handle>(), size_of::<Token>(), size_of::<State>()), (8, 56, 16, 24, 32));
    let d = Descriptor { magic: 0x3154434f4f545441, abi: 1, fields: 1, schema: 10, protocol: 20, flags: 0, supervisor: 30 };
    let bad = Descriptor { schema: 11, ..d };
    let empty = State { token: Token { owner: ptr::null(), incarnation: 0, transition: 0 }, generation: 0 };
    unsafe {
        for _ in 0..128 {
            let p = atto_pool_create_checked_v1(&d);
            assert!(!p.is_null());
            let a = Box::into_raw(Box::new(Resource { value: 1, calls: 0, pool: p, id: 0, reentry: -1 }));
            let b = Box::into_raw(Box::new(Resource { value: 2, calls: 0, pool: p, id: 0, reentry: -1 }));
            let mut out = 999;
            let ap = a.cast();
            let bp = b.cast();
            assert_eq!(atto_pool_stage_checked_owned_v1(p, ap, dispose, &bad, &mut out), 1);
            assert_eq!(out, 999);
            assert_eq!(atto_pool_stage_checked_owned_v1(p, ap, dispose, &d, &mut out), 0);
            (*a).id = out;
            assert_eq!(atto_pool_publish(p, (*a).id, 0), 0);
            let mut h = Handle { owner: ptr::null(), id: 0 };
            assert_eq!(atto_pool_open(p, &mut h), 0);
            let mut x = empty;
            let mut s = empty;
            assert_eq!(atto_pool_begin(p, h, &mut x), 0);
            assert_eq!(x.generation, (*a).id);
            assert_eq!(atto_pool_suspend(p, h, x.token, &mut s), 0);
            assert_eq!(atto_pool_stage_checked_owned_v1(p, bp, dispose, &d, &mut out), 0);
            (*b).id = out;
            assert_eq!(atto_pool_publish(p, (*b).id, 1), 0);
            assert_eq!(atto_pool_retire(p, (*a).id), 0);
            assert_eq!(atto_pool_collect(p, (*a).id), 3);
            assert_eq!((*a).calls, 0);
            assert_eq!(atto_pool_resume(p, h, x.token, &mut x), 2);
            assert_eq!(atto_pool_resume(p, h, s.token, &mut x), 0);
            assert_eq!(x.generation, (*a).id);
            let mut seen = 0u64;
            assert_eq!(atto_pool_visit_owned(p, h, x.token, visit, ptr::addr_of_mut!(seen).cast()), 0);
            assert_eq!(seen, 1);
            assert_eq!(atto_pool_finish(p, h, x.token), 0);
            assert_eq!(atto_pool_collect(p, (*a).id), 5);
            assert_eq!(atto_pool_collect(p, (*a).id), 0);
            assert_eq!(((*a).calls, (*a).reentry), (2, 3));
            assert_eq!(atto_pool_collect(p, (*a).id), 1);
            assert_eq!(atto_pool_begin(p, h, &mut x), 0);
            assert_eq!(x.generation, (*b).id);
            assert_eq!(atto_pool_visit_owned(p, h, x.token, visit, ptr::addr_of_mut!(seen).cast()), 0);
            assert_eq!(seen, 2);
            assert_eq!(atto_pool_finish(p, h, x.token), 0);
            assert_eq!(atto_pool_close(p, h), 0);
            assert_eq!(atto_pool_clear(p, 2), 0);
            assert_eq!(atto_pool_retire(p, (*b).id), 0);
            assert_eq!(atto_pool_collect(p, (*b).id), 5);
            assert_eq!(atto_pool_collect(p, (*b).id), 0);
            assert_eq!(((*b).calls, (*b).reentry), (2, 3));
            assert_eq!(atto_pool_destroy(p), 0);
            drop(Box::from_raw(a));
            drop(Box::from_raw(b));
        }
    }
    println!("128 Rust checked pool cutovers passed");
}
