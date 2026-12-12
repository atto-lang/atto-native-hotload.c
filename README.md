# atto-native-hotload.c

Shared native hot-loading infrastructure for Atto compiler runtimes.

This repository is the proposed home of the portable C17 ABI and native lifecycle mechanics for actor hot deployment, hot swapping and hot upgrades. It is independent of LLVM, JVM and CLR.

## Layout

- `include/`: public C ABI headers, consumable from C++ and FFI.
- `src/core/`: versioning and common runtime coordination.
- `src/arena/`: actor-owned data lifetime; never executable memory.
- `src/dispatch/`, `src/generation/`, `src/migration/`, `src/reclamation/`: publication, leases, transactional migration and retirement.
- `src/platform/`: POSIX, Windows and WASM-specific adapters.
- `bindings/`: Java, .NET and Rust integration.
- `tests/`, `benchmarks/`, `formal/`: verification and performance evidence.

## Build

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

For Java FFM, .NET P/Invoke and Rust dynamic FFI, configure with
`-DBUILD_SHARED_LIBS=ON`. With tests enabled, this requires Python 3 only to
exercise the shared C ABI through ctypes; the library itself has no Python
dependency. Install with `cmake --install build --config Release --prefix stage`.
Native CMake consumers can use `find_package(AttoHotload CONFIG REQUIRED)`
and link `Atto::atto_hotload`. The ABI and exports remain experimental.

## Scope and integration

The native engine is intended for LLVM, Java (FFM/JNI), .NET (native interop), Forge, Rust and Cranelift. WASM uses portable mechanics and a host/module adapter; HDL shares the deployment contract where applicable. JavaScript and Mini do not depend on the native engine.

The extraction candidate is [atto-source.llvm#2145](https://github.com/atto-lang/atto-source.llvm/pull/2145). Shared deployment policy should remain aligned with atto-common-source and the language specification. Backend schedulers retain responsibility for safe points, active turns and suspended frames.

This foundation implements an ABI version query and an experimental, bounded, internally synchronized generation ledger, and a bounded actor-state byte arena with checked allocation and independent cloning. A quiescent actor-cell prototype stages a cloned arena and publishes generation/schema metadata together under caller serialization. Registry-bound cells own generation pins; the ledger transfers trusted image handles only after retirement and zero pins. POSIX C-module swaps and bounded models are exercised by dedicated tests. The actor cell and arena still require external serialization. Synchronous trusted callbacks can dispatch through the cell's own leased image; migration and destruction are excluded during the callback. The SMT dispatch contract has an abstract inductive invariant, not a C implementation proof. No production loader or compiler-generated Atto actor dispatch is implemented yet. No production hot-load claims are made.

Trusted native code is not sandboxed by an arena. Future image admission must authenticate artifacts before loading, avoid writable/executable data mappings, and prevent reclamation while any code or callback lease is live.
