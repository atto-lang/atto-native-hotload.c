# Generation ledger model

`GenerationLedger.tla` specifies atomic, externally serialized ledger operations. A serving generation stays ready; leases refer to nonempty generations; retirement is distinct from collection; identifiers and tickets are monotonic. Publication and clear require the expected epoch. A retained ready generation can be republished for code-only rollback.

`GenerationLedger.cfg` bounds the abstract search to two allocated generation IDs, two issued tickets and four publication/clear epochs. These are analysis bounds, not production capacity limits. Stuttering is allowed, including rejected requests; the C API checker additionally observes status values and output parameters. No fairness or liveness assertion is made.

Run TLC using an independently verified TLA+ tools JAR:

```sh
cd formal/tla
java -cp /path/to/tla2tools.jar tlc2.TLC -config GenerationLedger.cfg GenerationLedger.tla
```

The TLA+ file is staged for checking; TLC has not run in this environment. Do not infer a proof or a TLC state count from the C experiment.

The separate C17 bounded checker (`tests/generation_bounded_test.c`) enumerates the finite abstract graph and replays one representative path to each state through the public API, checking every modeled candidate operation within the bounds. It is registered in CTest. GCC optimized and Clang ASan/UBSan each observed 538 abstract states and 8,912 checked outgoing transitions, with zero mismatches. Local negative controls rejected premature collection, stale-epoch acceptance and retirement of active code. This is model-based bounded testing, not a refinement proof of all concrete histories or a concurrency proof.

The runtime still requires external synchronization and does not yet manage executable image mappings, suspended guest frames, authenticated artifact admission, actor state migration or production scheduler integration.
