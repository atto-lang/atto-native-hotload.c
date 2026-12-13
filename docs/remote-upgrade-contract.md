# Remote native upgrade contract (proposal)

The native C engine has no network listener. A runtime deployment agent owns one outbound authenticated TLS connection to the controller; supervisors receive local typed commands. The controller pushes desired-state manifests; the agent pulls content-addressed artifacts. No network input is directly executable.

## Admission
Use a bounded canonical signed manifest binding deployment ID, target node/group, actor type, artifact digest and length, target architecture/OS, image ABI, state schema, expected generation, monotonic controller epoch and operation sequence. Verify signer authorization, target, freshness, size and compatibility before loading. Persist replay fences and operation receipts. Reject conflicting reuse of an operation ID; identical retries return the durable receipt. Use a configured artifact registry, not arbitrary manifest URLs. Verify the exact immutable bytes passed to the loader; prevent path substitution. Native images are trusted code, not sandboxed by arenas. Never execute unverified constructors. Do not permit writable executable mappings.

The optional byte-admission helper copies a bounded snapshot and calls a trusted host verifier; it does not implement cryptographic authentication or load code. Its descriptor compatibility adapter delegates to the canonical native descriptor policy, not a second independent ABI.

## Lifecycle
RECEIVED -> VERIFIED -> STAGED -> QUIESCING -> PREPARED -> COMMITTED -> DRAINED -> RETIRED.
Before COMMITTED, failure aborts staged state and resumes the previous generation. After COMMITTED, recovery reconciles the durable decision; rollback is a new authorized upgrade with a compatible reverse migration or checkpoint, never a blind pointer swap.
The scheduler fences new turns and drains active turns, suspended frames and callbacks before migration. Any code pointer escaping a turn must own a generation pin. A cancellation request is not proof of physical drain. The registry serializes its own operations; the actor cell and deployment coordinator still require external coordination to provide one publication boundary for dispatch, schema and state. No image unload until all pins are released and new acquisitions are fenced. The managed registry can own host resources through a disposer; the deployment agent must still establish a verified loader binding and coordinate safe retirement.

## Transport and recovery
Use bounded framed messages over mutually authenticated TLS, with deadlines, backpressure and reconnect reconciliation. Separate artifact transfer from control messages. Persist intent and terminal receipts, including node incarnation and generation. On restart, reconcile durable state before accepting work. Fail closed on disk exhaustion or unknown outcomes. No claim of distributed atomicity: rolling deployment reports per-node progress and stops on failed health gates.

## Qualification gates
Test invalid signatures, digest mismatch, replay, stale epochs, conflicting IDs, wrong ABI/architecture, oversized frames, interrupted downloads, path replacement, migration failure, suspended-frame pins, cancellation races, crash at each durable boundary, rollback incompatibility and partition/reconnect. Prove no publication before admission, no stale controller publication, no mixed code/schema/state observation and no unload with a live pin. Include negative controls that violate each invariant. Run backend conformance for LLVM, Rust, Cranelift, Forge, Java and .NET; portable WASM adapter separately.

This document specifies desired behavior only. It does not implement TLS, loading, durable storage, scheduler integration or proofs. Existing registry, formal and FFI tests do not prove remote deployment or compiler-generated guest integration.
