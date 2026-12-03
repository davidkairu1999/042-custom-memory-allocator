# Project 042 — Custom Memory Allocator

## Implemented scope

A C17 arena with its own initialization, allocation, free, destruction,
statistics and invariant-checking API. One bounded backing allocation contains
aligned in-band headers and payloads. Physical first-fit scans split useful
remainders; freeing coalesces adjacent holes. The executable demonstrates an
allocation failing because free space is separated, then succeeding after
coalescing.

## Architecture and decisions

The allocator stores private headers and traverses checked physical offsets.
It validates all metadata before mutation, rejects arithmetic overflow, and
compares free targets only for equality against known allocation starts. No
arbitrary supplied pointer is dereferenced or subtracted. Failed allocations
preserve existing state. Statistics derive from headers rather than cached
counters and obey a documented conservation equation.

The 1 MiB maximum, single-threaded API and O(block-count) validation favor readable
mechanisms and deterministic tests. The program does not intercept the process's
real allocator. Distinguishing requested and reserved bytes exposes internal
fragmentation directly.

## Verification and release

[Verification](verification.md) and [machine-readable results](verification.json)
record actual compiler versions, test counts, measured line/branch coverage,
sanitizer results and platform scope. [demo.txt](demo.txt) contains captured
execution output. GitHub release SHA and matching successful workflow evidence
are recorded by the publication checkpoint after those facts are verified.

The presence of tests or workflow configuration is not itself evidence that
those checks ran. Local macOS results and remote Linux results must remain
distinguishable.

The completed local run passed strict normal/debug builds, 14 named C cases
(760,448 assertions, including 2,000 model operations), eight executable cases,
separate ASan and UBSan suites, and the actual fragmentation demo. LLVM measured
182/189 source lines (96.30%) and 122/156 branch outcomes (78.21%). These are local
Apple Clang 21 arm64 macOS measurements. No third-party C vulnerability audit or
single-threaded TSan result is claimed.

## Limitations

The arena is single-threaded, supports fundamental alignment, returns uninitialized
payloads, and does not implement realloc. Clients must obey requested bounds and
lifetimes. A stale pointer can match a reused allocation address. The implementation
does not repair arbitrary metadata corruption, authenticate forged arena objects,
or claim production allocator suitability. ASan's backing-allocation view does
not cover every internal suballocation boundary.

## Personal learning and independent challenge

Documentation review, personal code walkthrough and independent change remain
pending. The reserved challenge is `arena_realloc` with failure preservation of
the old allocation; it is unimplemented. See the [learning guide](learning-guide.md)
for reading order, exercises and interview prompts.

## Evidence-based draft résumé bullet

Built a bounded C17 arena allocator with aligned first-fit allocation, block
splitting, adjacent-hole coalescing and invariant-based accounting; verified
fragmentation, invalid frees and allocation preservation through deterministic
model tests, actual executable checks and measured sanitizer/coverage runs.

This draft describes the implemented system and recorded verification. It does
not claim personal mastery, independent learning completion or production use.
