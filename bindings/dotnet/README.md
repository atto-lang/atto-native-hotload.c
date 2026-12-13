# .NET native interop smoke

Standalone P/Invoke smoke against the shared C library. Uses pointer-width `nuint` for C `size_t`, explicit C calling convention, and deterministic handle destruction. The source-local CI workflow separately exercises CoreCLR and Native AOT on Linux x64. No compiled Atto actor or managed hot-loading claim; execution pending.
