# Rust native interop smoke

Standalone Rust 2021 executable using the same native library. A small private RAII owner destroys each arena exactly once; the FFI signatures use pointer-width sizes. Intended as a fixture for both Rust and Cranelift integration, not a production wrapper. Execution pending.
