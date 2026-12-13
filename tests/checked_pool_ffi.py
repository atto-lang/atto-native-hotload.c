"""Host ABI witness: checked pool, by-value handles/tokens and reentrant upcalls."""
import ctypes as C
import sys

U64, PTR, INT = C.c_uint64, C.c_void_p, C.c_int
OK, INVALID, STALE, BUSY, LIMIT, DISPOSE_FAILED = range(6)

class Descriptor(C.Structure):
    _fields_ = [(x, U64) for x in ('magic', 'abi', 'fields', 'schema', 'protocol', 'flags', 'supervisor')]

class Handle(C.Structure):
    _fields_ = [('owner', PTR), ('id', U64)]

class Token(C.Structure):
    _fields_ = [('owner', PTR), ('incarnation', U64), ('transition', U64)]

class State(C.Structure):
    _fields_ = [('token', Token), ('generation', U64)]

DROP = C.CFUNCTYPE(INT, PTR)
VISIT = C.CFUNCTYPE(None, PTR, PTR)


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def main(path):
    require(C.sizeof(PTR) == 8 and C.sizeof(Descriptor) == 56 and
            C.sizeof(Handle) == 16 and C.sizeof(Token) == 24 and C.sizeof(State) == 32,
            '64-bit ABI layout mismatch')
    lib = C.CDLL(path)
    def bind(name, result, *args):
        fn = getattr(lib, 'atto_pool_' + name)
        fn.restype, fn.argtypes = result, args
        return fn
    create = bind('create_checked_v1', PTR, C.POINTER(Descriptor))
    destroy = bind('destroy', INT, PTR)
    stage = bind('stage_checked_owned_v1', INT, PTR, PTR, DROP, C.POINTER(Descriptor), C.POINTER(U64))
    publish = bind('publish', INT, PTR, U64, U64)
    clear = bind('clear', INT, PTR, U64)
    retire = bind('retire', INT, PTR, U64)
    collect = bind('collect', INT, PTR, U64)
    open_frame = bind('open', INT, PTR, C.POINTER(Handle))
    close = bind('close', INT, PTR, Handle)
    begin = bind('begin', INT, PTR, Handle, C.POINTER(State))
    suspend = bind('suspend', INT, PTR, Handle, Token, C.POINTER(State))
    resume = bind('resume', INT, PTR, Handle, Token, C.POINTER(State))
    finish = bind('finish', INT, PTR, Handle, Token)
    visit = bind('visit_owned', INT, PTR, Handle, Token, VISIT, PTR)
    d = Descriptor(0x3154434f4f545441, 1, 1, 10, 20, 0, 30)
    bad = Descriptor(0x3154434f4f545441, 1, 1, 11, 20, 0, 30)
    for _ in range(128):
        p = create(C.byref(d))
        require(p, 'create')
        old, new, denied = U64(1), U64(2), U64(3)
        calls, seen = [], []
        ids = {}
        @DROP
        def drop(ptr):
            # Record, do not raise across the C callback boundary.
            calls.append((ptr, collect(p, ids[ptr])))
            return int(sum(a == ptr for a, _ in calls) == 1)
        @VISIT
        def observe(ptr, _context):
            seen.append(C.cast(ptr, C.POINTER(U64)).contents.value)
        a, b, out = U64(), U64(), U64(999)
        require(stage(p, C.byref(denied), drop, C.byref(bad), C.byref(out)) == INVALID and out.value == 999, 'incompatible stage')
        require(stage(p, C.byref(old), drop, C.byref(d), C.byref(a)) == OK, 'stage old')
        ids[C.addressof(old)] = a.value
        require(publish(p, a.value, 0) == OK, 'publish old')
        h, k = Handle(), Handle()
        require(open_frame(p, C.byref(h)) == OK and open_frame(p, C.byref(k)) == OK, 'open frames')
        x, suspended, resumed, y = State(), State(), State(), State()
        require(begin(p, h, C.byref(x)) == OK and x.generation == a.value, 'begin old')
        require(suspend(p, h, x.token, C.byref(suspended)) == OK, 'suspend old')
        require(stage(p, C.byref(new), drop, C.byref(d), C.byref(b)) == OK, 'stage new')
        ids[C.addressof(new)] = b.value
        require(publish(p, b.value, 1) == OK and retire(p, a.value) == OK, 'cutover')
        require(collect(p, a.value) == BUSY and not calls, 'old pin')
        require(resume(p, h, x.token, C.byref(resumed)) == STALE, 'stale token')
        require(begin(p, k, C.byref(y)) == OK and y.generation == b.value, 'begin new')
        require(visit(p, k, y.token, observe, None) == OK and finish(p, k, y.token) == OK, 'new visit')
        require(resume(p, h, suspended.token, C.byref(resumed)) == OK and resumed.generation == a.value, 'resume old')
        require(visit(p, h, resumed.token, observe, None) == OK and seen == [2, 1], 'image identity')
        require(finish(p, h, resumed.token) == OK, 'finish old')
        require(collect(p, a.value) == DISPOSE_FAILED and collect(p, a.value) == OK, 'retry old')
        require(collect(p, a.value) == INVALID, 'duplicate old collection')
        require(close(p, h) == OK and close(p, k) == OK, 'close frames')
        require(clear(p, 2) == OK and retire(p, b.value) == OK, 'retire new')
        require(collect(p, b.value) == DISPOSE_FAILED and collect(p, b.value) == OK, 'retry new')
        require(calls == [(C.addressof(old), BUSY)] * 2 + [(C.addressof(new), BUSY)] * 2, 'reentrant disposal accounting')
        require(destroy(p) == OK, 'destroy')
    print('128 checked FFI cutovers, 256 visits and 512 reentrant disposal upcalls passed')

if __name__ == '__main__':
    main(sys.argv[1])
