# Actor state arena

Experimental fixed-capacity zero-initialized byte storage with checked offset arithmetic, logical alignment, bounded reads/writes and independent cloning for prospective migration. It does not expose native pointers, enforce per-object boundaries, authenticate owner identity, provide secure erasure, or guarantee OS page permissions. The caller must serialize operations and ensure handles remain live. It does not contain executable code. A clone is an independent copy, not an atomic migration transaction.
