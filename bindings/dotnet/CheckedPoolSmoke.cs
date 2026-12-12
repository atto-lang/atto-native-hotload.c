using System;
using System.Runtime.InteropServices;

internal static class CheckedPoolSmoke
{
    private const string Lib = "atto_hotload";
    [StructLayout(LayoutKind.Sequential)]
    private struct Descriptor { public ulong Magic, Abi, Fields, Schema, Protocol, Flags, Supervisor; }
    [StructLayout(LayoutKind.Sequential)]
    private struct Handle { public IntPtr Owner; public ulong Id; }
    [StructLayout(LayoutKind.Sequential)]
    private struct Token { public IntPtr Owner; public ulong Incarnation, Transition; }
    [StructLayout(LayoutKind.Sequential)]
    private struct State { public Token Token; public ulong Generation; }
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int DropFn(IntPtr resource);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void VisitFn(IntPtr resource, IntPtr context);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr atto_pool_create_checked_v1(ref Descriptor d);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_destroy(IntPtr p);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_stage_checked_owned_v1(IntPtr p, IntPtr r, DropFn drop, ref Descriptor d, ref ulong id);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_publish(IntPtr p, ulong id, ulong epoch);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_clear(IntPtr p, ulong epoch);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_retire(IntPtr p, ulong id);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_collect(IntPtr p, ulong id);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_open(IntPtr p, ref Handle h);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_close(IntPtr p, Handle h);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_begin(IntPtr p, Handle h, ref State state);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_suspend(IntPtr p, Handle h, Token t, ref State state);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_resume(IntPtr p, Handle h, Token t, ref State state);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_finish(IntPtr p, Handle h, Token t);
    [DllImport(Lib, CallingConvention = CallingConvention.Cdecl)]
    private static extern int atto_pool_visit_owned(IntPtr p, Handle h, Token t, VisitFn visit, IntPtr context);
    private static void Check(bool ok, string message)
    {
        if (!ok) throw new InvalidOperationException(message);
    }
    // Native storage and delegate roots stay live through the final collection.
    private static int DisposeResource(IntPtr r)
    {
        long calls = Marshal.ReadInt64(r, 8) + 1;
        Marshal.WriteInt64(r, 8, calls);
        return calls == 1 ? 1 : 0;
    }
    private static void VisitResource(IntPtr r, IntPtr context) =>
        Marshal.WriteInt64(context, Marshal.ReadInt64(r));
    internal static void Run()
    {
        Check(IntPtr.Size == 8 && Marshal.SizeOf<Descriptor>() == 56 &&
            Marshal.SizeOf<Handle>() == 16 && Marshal.SizeOf<Token>() == 24 &&
            Marshal.SizeOf<State>() == 32, "64-bit ABI layout");
        var d = new Descriptor { Magic = 0x3154434f4f545441, Abi = 1, Fields = 1,
            Schema = 10, Protocol = 20, Flags = 0, Supervisor = 30 };
        var bad = d; bad.Schema = 11;
        DropFn drop = DisposeResource;
        VisitFn visit = VisitResource;
        for (int i = 0; i < 128; i++)
        {
            IntPtr a = Marshal.AllocHGlobal(16), b = Marshal.AllocHGlobal(16),
                seen = Marshal.AllocHGlobal(8);
            Marshal.WriteInt64(a, 1); Marshal.WriteInt64(a, 8, 0);
            Marshal.WriteInt64(b, 2); Marshal.WriteInt64(b, 8, 0);
            IntPtr p = atto_pool_create_checked_v1(ref d);
            Check(p != IntPtr.Zero, "create");
            ulong old = 999, next = 999;
            Check(atto_pool_stage_checked_owned_v1(p, a, drop, ref bad, ref old) == 1 && old == 999, "reject");
            Check(atto_pool_stage_checked_owned_v1(p, a, drop, ref d, ref old) == 0, "stage old");
            Check(atto_pool_publish(p, old, 0) == 0, "publish old");
            Handle h = new Handle { Owner = IntPtr.Zero, Id = 0 };
            State x = new State { Token = new Token { Owner = IntPtr.Zero, Incarnation = 0, Transition = 0 }, Generation = 0 };
            State s = x;
            Check(atto_pool_open(p, ref h) == 0 && h.Owner == p && h.Id != 0, "open");
            Check(atto_pool_begin(p, h, ref x) == 0 && x.Generation == old &&
                x.Token.Owner != IntPtr.Zero && x.Token.Incarnation != 0 && x.Token.Transition != 0, "begin old");
            Check(atto_pool_suspend(p, h, x.Token, ref s) == 0, "suspend");
            Check(atto_pool_stage_checked_owned_v1(p, b, drop, ref d, ref next) == 0, "stage new");
            Check(atto_pool_publish(p, next, 1) == 0 && atto_pool_retire(p, old) == 0, "cutover");
            Check(atto_pool_collect(p, old) == 3 && Marshal.ReadInt64(a, 8) == 0, "pin");
            State resumed = new State { Token = s.Token, Generation = 999 };
            Check(atto_pool_resume(p, h, x.Token, ref resumed) == 2 && resumed.Generation == 999, "stale token");
            Check(atto_pool_resume(p, h, s.Token, ref resumed) == 0 && resumed.Generation == old, "resume");
            Check(atto_pool_visit_owned(p, h, resumed.Token, visit, seen) == 0 && Marshal.ReadInt64(seen) == 1, "visit old");
            Check(atto_pool_finish(p, h, resumed.Token) == 0, "finish old");
            Check(atto_pool_collect(p, old) == 5 && atto_pool_collect(p, old) == 0 &&
                Marshal.ReadInt64(a, 8) == 2, "retry old");
            Check(atto_pool_collect(p, old) == 1, "duplicate collection");
            Check(atto_pool_begin(p, h, ref x) == 0 && x.Generation == next, "begin new");
            Check(atto_pool_visit_owned(p, h, x.Token, visit, seen) == 0 && Marshal.ReadInt64(seen) == 2, "visit new");
            Check(atto_pool_finish(p, h, x.Token) == 0 && atto_pool_close(p, h) == 0, "close");
            Check(atto_pool_clear(p, 2) == 0 && atto_pool_retire(p, next) == 0, "retire new");
            Check(atto_pool_collect(p, next) == 5 && atto_pool_collect(p, next) == 0 &&
                Marshal.ReadInt64(b, 8) == 2, "retry new");
            Check(atto_pool_destroy(p) == 0, "destroy");
            Marshal.FreeHGlobal(a); Marshal.FreeHGlobal(b); Marshal.FreeHGlobal(seen);
        }
        GC.KeepAlive(drop); GC.KeepAlive(visit);
        Console.WriteLine("128 .NET checked pool cutovers passed");
    }
}
