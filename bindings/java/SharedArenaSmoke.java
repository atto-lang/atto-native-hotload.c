import java.lang.foreign.Arena;
import java.lang.foreign.FunctionDescriptor;
import java.lang.foreign.Linker;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.SymbolLookup;
import java.lang.foreign.ValueLayout;
import java.lang.invoke.MethodHandle;
import java.nio.file.Path;

/** Standalone 64-bit JVM foreign ABI smoke; not an Atto actor backend. */
public final class SharedArenaSmoke {
    private static final ValueLayout.OfLong SIZE = ValueLayout.JAVA_LONG;
    private static void check(boolean ok, String message) {
        if (!ok) throw new IllegalStateException(message);
    }

    private static MethodHandle bind(SymbolLookup lib, String name,
                                     FunctionDescriptor descriptor) {
        return Linker.nativeLinker().downcallHandle(
                lib.find(name).orElseThrow(), descriptor);
    }

    public static void main(String[] args) throws Throwable {
        check(ValueLayout.ADDRESS.byteSize() == 8, "64-bit ABI required");
        try (Arena scope = Arena.ofConfined()) {
            SymbolLookup lib = SymbolLookup.libraryLookup(Path.of(args[0]).toAbsolutePath(), scope);
            var version = bind(lib, "atto_hotload_abi_version", FunctionDescriptor.of(ValueLayout.JAVA_INT));
            var create = bind(lib, "atto_arena_create", FunctionDescriptor.of(ValueLayout.ADDRESS, SIZE));
            var destroy = bind(lib, "atto_arena_destroy", FunctionDescriptor.ofVoid(ValueLayout.ADDRESS));
            var clone = bind(lib, "atto_arena_clone", FunctionDescriptor.of(ValueLayout.ADDRESS, ValueLayout.ADDRESS));
            var alloc = bind(lib, "atto_arena_alloc", FunctionDescriptor.of(ValueLayout.JAVA_INT,
                    ValueLayout.ADDRESS, SIZE, SIZE, ValueLayout.ADDRESS));
            var read = bind(lib, "atto_arena_read", FunctionDescriptor.of(ValueLayout.JAVA_INT,
                    ValueLayout.ADDRESS, SIZE, ValueLayout.ADDRESS, SIZE));
            var write = bind(lib, "atto_arena_write", FunctionDescriptor.of(ValueLayout.JAVA_INT,
                    ValueLayout.ADDRESS, SIZE, ValueLayout.ADDRESS, SIZE));
            check((int) version.invokeExact() == 1, "wrong provisional ABI");
            MemorySegment original = (MemorySegment) create.invokeExact(32L);
            check(original.address() != 0, "create failed");
            MemorySegment candidate = MemorySegment.NULL;
            try {
                MemorySegment offset = scope.allocate(SIZE);
                MemorySegment input = scope.allocate(ValueLayout.JAVA_LONG);
                MemorySegment output = scope.allocate(ValueLayout.JAVA_LONG);
                check((int) alloc.invokeExact(original, 8L, 8L, offset) == 0
                        && offset.get(SIZE, 0) == 0, "alloc failed");
                input.set(ValueLayout.JAVA_LONG, 0, 42L);
                check((int) write.invokeExact(original, 0L, input, 8L) == 0, "write failed");
                candidate = (MemorySegment) clone.invokeExact(original);
                check(candidate.address() != 0, "clone failed");
                input.set(ValueLayout.JAVA_LONG, 0, 99L);
                check((int) write.invokeExact(candidate, 0L, input, 8L) == 0, "candidate write failed");
                check((int) read.invokeExact(original, 0L, output, 8L) == 0
                        && output.get(ValueLayout.JAVA_LONG, 0) == 42L, "original changed");
                check((int) read.invokeExact(candidate, 0L, output, 8L) == 0
                        && output.get(ValueLayout.JAVA_LONG, 0) == 99L, "candidate wrong");
                check((int) read.invokeExact(candidate, 8L, output, 8L) != 0, "invalid read accepted");
            } finally {
                if (candidate.address() != 0) destroy.invokeExact(candidate);
                destroy.invokeExact(original);
            }
        }
        System.out.println("Java FFM arena smoke passed");
    }
}
