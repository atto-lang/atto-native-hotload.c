"""Bounded differential model: independent clones and rejected FFI operations."""
import ctypes as C
import itertools
import sys


def check(ok):
    if not ok:
        raise RuntimeError('arena FFI model mismatch')


def run(path):
    lib = C.CDLL(path)
    P, S, I = C.c_void_p, C.c_size_t, C.c_int

    def bind(name, result, *args):
        f = getattr(lib, 'atto_arena_' + name)
        f.restype, f.argtypes = result, list(args)
        return f

    create = bind('create', P, S)
    destroy = bind('destroy', None, P)
    clone = bind('clone', P, P)
    used = bind('used', S, P)
    alloc = bind('alloc', I, P, S, S, C.POINTER(S))
    write = bind('write', I, P, S, P, S)
    read = bind('read', I, P, S, P, S)
    actions = [('alloc', 1, 1), ('alloc', 2, 2), ('alloc', 1, 3),
               ('alloc', S(-1).value, 1), ('write', 0, 7), ('write', 1, 9),
               ('write', S(-1).value, 3)]
    observations = 0
    for cap in range(1, 5):
        for history in itertools.product(actions, repeat=3):
            a = create(cap)
            check(a)
            b = None
            try:
                model = bytearray()
                for op, x, y in history[:2]:
                    step(a, model, cap, op, x, y, alloc, write)
                b = clone(a)
                check(b)
                other = model.copy()
                op, x, y = history[2]
                step(b, other, cap, op, x, y, alloc, write)
                for handle, expected in ((a, model), (b, other)):
                    check(used(handle) == len(expected))
                    for i, byte in enumerate(expected):
                        out = C.c_ubyte(255)
                        check(read(handle, i, C.byref(out), 1) == 0 and out.value == byte)
                    out = C.c_ubyte(255)
                    check(read(handle, len(expected), C.byref(out), 1) != 0 and out.value == 255)
                    observations += 1
            finally:
                if b:
                    destroy(b)
                destroy(a)
    print(f'arena FFI model: {observations} state observations passed')


def step(handle, model, cap, op, x, y, alloc, write):
    if op == 'alloc':
        out = C.c_size_t(999)
        status = alloc(handle, x, y, C.byref(out))
        if y == 3:
            check(status == 1 and out.value == 999)
        else:
            start = ((len(model) + y - 1) // y) * y
            if start + x > cap:
                check(status == 2 and out.value == 999)
            else:
                check(status == 0 and out.value == start)
                model.extend(bytes(start + x - len(model)))
    else:
        value = C.c_ubyte(y)
        status = write(handle, x, C.byref(value), 1)
        if x < len(model):
            check(status == 0)
            model[x] = y
        else:
            check(status == 1)


if __name__ == '__main__':
    run(sys.argv[1])
