use std::ffi::c_void;
use std::ptr::NonNull;

#[link(name = "atto_hotload")]
extern "C" {
    fn atto_hotload_abi_version() -> u32;
    fn atto_arena_create(capacity: usize) -> *mut c_void;
    fn atto_arena_destroy(arena: *mut c_void);
    fn atto_arena_clone(arena: *const c_void) -> *mut c_void;
    fn atto_arena_used(arena: *const c_void) -> usize;
    fn atto_arena_alloc(arena: *mut c_void, size: usize, align: usize, offset: *mut usize) -> i32;
    fn atto_arena_read(arena: *const c_void, offset: usize, dst: *mut c_void, size: usize) -> i32;
    fn atto_arena_write(arena: *mut c_void, offset: usize, src: *const c_void, size: usize) -> i32;
}

// Owns one native handle. No public raw pointer or Clone implementation.
struct Arena(NonNull<c_void>);
impl Drop for Arena {
    fn drop(&mut self) {
        unsafe { atto_arena_destroy(self.0.as_ptr()) }
    }
}
fn main() {
    unsafe {
        assert_eq!(atto_hotload_abi_version(), 1);
        let original = Arena(NonNull::new(atto_arena_create(32)).expect("create"));
        let mut offset = usize::MAX;
        assert_eq!(atto_arena_alloc(original.0.as_ptr(), 8, 8, &mut offset), 0);
        assert_eq!(offset, 0);
        let mut value: u64 = 42;
        assert_eq!(atto_arena_write(original.0.as_ptr(), 0, (&value as *const u64).cast(), 8), 0);
        let candidate = Arena(NonNull::new(atto_arena_clone(original.0.as_ptr())).expect("clone"));
        assert_eq!(atto_arena_used(candidate.0.as_ptr()), 8);
        value = 99;
        assert_eq!(atto_arena_write(candidate.0.as_ptr(), 0, (&value as *const u64).cast(), 8), 0);
        let mut actual: u64 = 0;
        assert_eq!(atto_arena_read(original.0.as_ptr(), 0, (&mut actual as *mut u64).cast(), 8), 0);
        assert_eq!(actual, 42);
        assert_eq!(atto_arena_read(candidate.0.as_ptr(), 0, (&mut actual as *mut u64).cast(), 8), 0);
        assert_eq!(actual, 99);
        assert_ne!(atto_arena_read(candidate.0.as_ptr(), 8, (&mut actual as *mut u64).cast(), 8), 0);
        assert_ne!(atto_arena_alloc(candidate.0.as_ptr(), usize::MAX, 8, &mut offset), 0);
        assert_eq!(atto_arena_used(candidate.0.as_ptr()), 8);
    }
    println!("Rust native arena FFI smoke passed");
}
