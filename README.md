# 042 — Custom Memory Allocator

A bounded, single-threaded C17 arena allocator with first-fit allocation,
maximal fundamental alignment, block splitting, adjacent free-block coalescing,
checked invariants and a deterministic fragmentation demonstration. It uses its
own API and does not replace or intercept the process's normal `malloc`/`free`.

## Build, test and demonstrate

Requirements: Clang or GCC, Make and Python 3 for executable integration tests and
the LLVM coverage driver. Runtime code depends only on the C standard library.
The repository's clean-checkout GitHub Actions workflow targets Linux; actual
remote outcomes and supported local macOS verification are recorded separately.

```sh
make
./build/arena-demo --demo
./build/arena-demo --help
make debug
make test
make asan
make ubsan
make coverage
make demo
```

`make CC=gcc` selects GCC for an ordinary build. Coverage requires Clang and its
matching `llvm-profdata`/`llvm-cov`; the script finds matching version-suffixed
Linux tools and Apple's `xcrun` tools. Debug, ASan, UBSan and coverage builds have
separate subdirectories. `make clean` removes generated `build/` outputs.

## API example

```c
#include "arena.h"
#include <string.h>

Arena arena = {0};
if (arena_init(&arena, 4096) != ARENA_OK) {
    /* Report invalid bounds or host allocation failure. */
}
char *text = arena_alloc(&arena, 6);
if (text != NULL) {
    memcpy(text, "hello", 6);
    ArenaResult result = arena_free(&arena, text);
    (void)result; /* Check this result in an actual caller. */
}
arena_destroy(&arena);
```

Initialize the arena to `{0}` before first use. Its fields belong to the
allocator: do not edit them or copy a live arena by value. `arena_init` refuses
reinitialization until destruction. Capacity is at most 1 MiB and rounds down to
`_Alignof(max_align_t)`; it must accommodate one aligned header and one aligned
payload unit. Zero-sized and overflowing requests return `NULL` without mutation.

`arena_alloc` returns memory aligned for fundamental C types. Write only within
the requested length. `arena_free` accepts an exact, currently owned allocation
address; foreign, interior, null and repeated frees are rejected. A repeated
free whose header survived returns `ARENA_DOUBLE_FREE`; if coalescing absorbed
that header, it returns `ARENA_INVALID`. Both leave state unchanged.

`arena_stats` reports backing bytes, metadata bytes, requested live bytes,
reserved live payload bytes, free bytes, free-block count, largest available
block and live-allocation count. Reserved payload includes alignment and any
unsplittable tail; it excludes metadata. The accounting identity is:

```text
arena_bytes = metadata_bytes + reserved_live + free_bytes
```

`arena_check` returns 1 for a consistent arena, including the empty state after
destruction. `arena_destroy` releases all backing storage and is idempotent.

## Scope and evidence

This allocator is single-threaded and bounded. Allocation, free and inspection
scan physical blocks; there are no OS mappings, thread synchronization,
malloc interception or production allocator claims. Freed pointers must not be
used again. A stale pointer may equal a later allocation at the same address;
this API cannot distinguish those lifetimes.

ASan can detect misuse of the backing allocation, but it does not automatically
understand every internal allocation boundary. Invariants and byte-pattern tests
provide complementary evidence. Sanitizer success does not prove all memory
errors absent.

- [Architecture](docs/architecture.md)
- [Actual verification and measured coverage](docs/verification.md)
- [Actual terminal demonstration](docs/demo.txt)
- [Learning guide](docs/learning-guide.md)
- [Structured project report](docs/project-report.md)

Personal review, code walkthrough and independent change remain pending. The
reserved `arena_realloc` challenge is intentionally unimplemented.
