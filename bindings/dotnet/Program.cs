using System;
using System.Runtime.InteropServices;

internal static class Program
{
    private const string Lib = "atto_hotload";

    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern uint atto_hotload_abi_version();
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr atto_arena_create(nuint capacity);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern void atto_arena_destroy(IntPtr arena);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr atto_arena_clone(IntPtr arena);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern nuint atto_arena_used(IntPtr arena);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_arena_alloc(IntPtr arena, nuint size, nuint align, out nuint offset);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_arena_read(IntPtr arena, nuint offset, out ulong value, nuint size);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_arena_write(IntPtr arena, nuint offset, ref ulong value, nuint size);

    private static void Check(bool condition, string message)
    {
        if (!condition) throw new InvalidOperationException(message);
    }

    private static void Main()
    {
        Check(atto_hotload_abi_version() == 1, "ABI version mismatch");
        IntPtr original = atto_arena_create(32);
        Check(original != IntPtr.Zero, "create failed");
        IntPtr candidate = IntPtr.Zero;
        try
        {
            Check(atto_arena_alloc(original, 8, 8, out nuint offset) == 0 && offset == 0,
                "alloc failed");
            ulong value = 42;
            Check(atto_arena_write(original, 0, ref value, 8) == 0, "write failed");
            candidate = atto_arena_clone(original);
            Check(candidate != IntPtr.Zero && atto_arena_used(candidate) == 8, "clone failed");
            value = 99;
            Check(atto_arena_write(candidate, 0, ref value, 8) == 0, "candidate write failed");
            Check(atto_arena_read(original, 0, out ulong actual, 8) == 0 && actual == 42,
                "original changed");
            Check(atto_arena_read(candidate, 0, out actual, 8) == 0 && actual == 99,
                "candidate wrong");
            Check(atto_arena_read(candidate, 8, out actual, 8) != 0, "invalid read accepted");
            Check(atto_arena_alloc(candidate, nuint.MaxValue, 8, out _) != 0
                && atto_arena_used(candidate) == 8, "oversized alloc changed state");
        }
        finally
        {
            if (candidate != IntPtr.Zero) atto_arena_destroy(candidate);
            atto_arena_destroy(original);
        }
        Console.WriteLine("dotnet native arena FFI smoke passed");
        CheckedPoolSmoke.Run();
    }
}
