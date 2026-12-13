import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SymbolLookup;
import java.lang.foreign.ValueLayout;
import java.lang.invoke.MethodHandle;
import java.lang.invoke.MethodHandles;
import java.lang.invoke.MethodType;
import java.nio.file.Path;

/** Host FFM qualification only; not compiled Atto actor execution. */
public final class CheckedPoolSmoke {
    private static final ValueLayout.OfLong U64 = ValueLayout.JAVA_LONG;
    private static final ValueLayout.OfInt STATUS = ValueLayout.JAVA_INT;
    private static final int OK = 0, INVALID = 1, BUSY = 3, DISPOSE_FAILED = 5;
    private static void check(boolean ok, String message) {
        if (!ok) throw new IllegalStateException(message);
    }
    private static MethodHandle bind(SymbolLookup lib, String name, FunctionDescriptor descriptor) {
        return Linker.nativeLinker().downcallHandle(lib.find(name).orElseThrow(), descriptor);
    }
    private static int dispose(MemorySegment resource) {
        MemorySegment counter = resource.reinterpret(8);
        long calls = counter.get(U64, 0) + 1;
        counter.set(U64, 0, calls);
        return calls == 1 ? 1 : 0;
    }
    public static void main(String[] args) throws Throwable {
        check(ValueLayout.ADDRESS.byteSize() == 8, "64-bit ABI required");
        try (Arena scope = Arena.ofConfined()) {
            var address = ValueLayout.ADDRESS;
            var lib = SymbolLookup.libraryLookup(Path.of(args[0]).toAbsolutePath(), scope);
            var create = bind(lib, "atto_pool_create_checked_v1", FunctionDescriptor.of(address, address));
            var destroy = bind(lib, "atto_pool_destroy", FunctionDescriptor.of(STATUS, address));
            var raw = bind(lib, "atto_pool_stage", FunctionDescriptor.of(STATUS, address, address));
            var stage = bind(lib, "atto_pool_stage_checked_owned_v1", FunctionDescriptor.of(STATUS, address, address, address, address, address));
            var publish = bind(lib, "atto_pool_publish", FunctionDescriptor.of(STATUS, address, U64, U64));
            var clear = bind(lib, "atto_pool_clear", FunctionDescriptor.of(STATUS, address, U64));
            var retire = bind(lib, "atto_pool_retire", FunctionDescriptor.of(STATUS, address, U64));
            var collect = bind(lib, "atto_pool_collect", FunctionDescriptor.of(STATUS, address, U64));
            var callback = MethodHandles.lookup().findStatic(CheckedPoolSmoke.class, "dispose", MethodType.methodType(int.class, MemorySegment.class));
            var stub = Linker.nativeLinker().upcallStub(callback, FunctionDescriptor.of(STATUS, address), scope);
            var descriptor = scope.allocate(56, 8);
            long[] fields = {0x3154434f4f545441L, 1, 1, 10, 20, 0, 30};
            var bad = scope.allocate(56, 8);
            for (int i = 0; i < fields.length; ++i) {
                descriptor.set(U64, i * 8L, fields[i]);
                bad.set(U64, i * 8L, fields[i]);
            }
            bad.set(U64, 24, 11L);
            var resource = scope.allocate(U64);
            var output = scope.allocate(U64);
            for (int i = 0; i < 128; ++i) {
                resource.set(U64, 0, 0L);
                output.set(U64, 0, 999L);
                MemorySegment pool = (MemorySegment) create.invokeExact(descriptor);
                check(pool.address() != 0, "create");
                check((int) raw.invokeExact(pool, output) == INVALID && output.get(U64, 0) == 999L, "raw stage");
                check((int) stage.invokeExact(pool, resource, stub, bad, output) == INVALID && output.get(U64, 0) == 999L, "schema mismatch");
                check((int) stage.invokeExact(pool, resource, stub, descriptor, output) == OK, "stage");
                long id = output.get(U64, 0);
                check((int) publish.invokeExact(pool, id, 0L) == OK, "publish");
                check((int) destroy.invokeExact(pool) == BUSY, "live pool destroyed");
                check((int) clear.invokeExact(pool, 1L) == OK, "clear");
                check((int) retire.invokeExact(pool, id) == OK, "retire");
                check((int) collect.invokeExact(pool, id) == DISPOSE_FAILED && resource.get(U64, 0) == 1L, "retry required");
                check((int) collect.invokeExact(pool, id) == OK && resource.get(U64, 0) == 2L, "retry failed");
                check((int) collect.invokeExact(pool, id) == INVALID && resource.get(U64, 0) == 2L, "duplicate disposal");
                check((int) destroy.invokeExact(pool) == OK, "destroy");
            }
        }
        System.out.println("128 Java FFM checked pool rounds and 256 disposal upcalls passed");
    }
}
