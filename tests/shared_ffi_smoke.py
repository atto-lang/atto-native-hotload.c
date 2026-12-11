"""Exercise the actual shared C library through a foreign ABI."""
import ctypes as C
import sys


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


def main(path):
    lib = C.CDLL(path)

    def bind(name, result, *args):
        fn = getattr(lib, name)
        fn.restype = result
        fn.argtypes = list(args)
        return fn

    version = bind("atto_hotload_abi_version", C.c_uint32)
    create = bind("atto_arena_create", C.c_void_p, C.c_size_t)
    destroy = bind("atto_arena_destroy", None, C.c_void_p)
    clone = bind("atto_arena_clone", C.c_void_p, C.c_void_p)
    used = bind("atto_arena_used", C.c_size_t, C.c_void_p)
    alloc = bind("atto_arena_alloc", C.c_int, C.c_void_p, C.c_size_t,
                 C.c_size_t, C.POINTER(C.c_size_t))
    read = bind("atto_arena_read", C.c_int, C.c_void_p, C.c_size_t,
                C.c_void_p, C.c_size_t)
    write = bind("atto_arena_write", C.c_int, C.c_void_p, C.c_size_t,
                 C.c_void_p, C.c_size_t)
    check(version() == 1, "unexpected provisional ABI")
    a = create(32)
    check(a, "arena creation failed")
    b = None
    try:
        offset = C.c_size_t(999)
        check(alloc(a, 8, 8, C.byref(offset)) == 0 and offset.value == 0,
              "allocation failed")
        data = C.c_uint64(42)
        out = C.c_uint64()
        check(write(a, 0, C.byref(data), 8) == 0, "write failed")
        b = clone(a)
        check(b and used(b) == 8, "clone failed")
        data.value = 99
        check(write(b, 0, C.byref(data), 8) == 0, "clone write failed")
        check(read(a, 0, C.byref(out), 8) == 0 and out.value == 42,
              "original state changed")
        check(read(b, 0, C.byref(out), 8) == 0 and out.value == 99,
              "candidate state incorrect")
        check(read(b, 8, C.byref(out), 8) != 0, "out-of-range read accepted")
        check(alloc(b, C.c_size_t(-1).value, 8, C.byref(offset)) != 0
              and used(b) == 8, "oversized allocation changed state")
    finally:
        if b:
            destroy(b)
        destroy(a)
    print("shared library FFI smoke passed")


if __name__ == "__main__":
    main(sys.argv[1])
