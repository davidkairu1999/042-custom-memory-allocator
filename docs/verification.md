# Verification evidence

Local execution date: **2026-12-02**. Platform: **Darwin arm64**. Compiler:
**Apple clang version 21.0.0 (clang-2100.3.34.2)**. Integration runtime:
**Python 3.10.11**. Results below were produced by actual commands, after
`make clean`; machine-readable totals are in [verification.json](verification.json).

| Check | Actual local result |
| --- | --- |
| `make all` | PASS — C17, `-Wall -Wextra -Wpedantic -Werror`, optimized build |
| `make debug` | PASS — separate `-O0 -g3` executable |
| `make test` | PASS — 14 named C cases, 760,448 assertions; 8 executable integration tests |
| `make asan` | PASS — the same 14 C cases and 8 executable tests, AddressSanitizer build |
| `make ubsan` | PASS — the same 14 C cases and 8 executable tests, UndefinedBehaviorSanitizer with nonrecovering errors |
| `make coverage` | PASS — LLVM instrumented C harness and actual executable tests |
| `make demo` | PASS — actual fragmentation failure, coalescing success and full recovery |

Assertions are checks within the 14 C cases, not 760,448 separate tests. The
randomized case performs 2,000 seeded operations across 64 shadow slots and checks
live byte patterns, ownership, nonoverlap, alignment and accounting after every
operation. Repeated sanitizer and coverage executions do not add unique cases.

## Measured source coverage

LLVM coverage combines profiles from the C harness and real executable runs,
excluding `tests/` source. It reports lines and branch outcomes separately:

| Scope | Lines | Branch outcomes | Functions |
| --- | --- | --- | --- |
| `src/arena.c` | 140/141 (99.29%) | 92/106 (86.79%) | 13/13 (100%) |
| `src/main.c` | 42/48 (87.50%) | 30/50 (60.00%) | 3/3 (100%) |
| Total | **182/189 (96.30%)** | **122/156 (78.21%)** | **16/16 (100%)** |

Uncovered branches include defensive metadata combinations and demonstration
failure paths. No percentage threshold was used to label these measured results
successful. Full local logs remain in ignored `build/release-evidence/`; generated
LLVM text and JSON reports are in `build/coverage/`. CI uploads its own coverage
text report, which may differ in exact compiler/platform counts.

## Negative paths and invariants

Directed cases cover initialization bounds and repeated initialization, injected
host allocation failure, alignment, first fit, splitting, coalescing from both
sides, exact fit, unsplittable tails, exhaustion, recovery, maximum capacity,
foreign/interior/null/double frees, overflow and state preservation. Additional
tests deliberately corrupt only an owned header, verify denied mutations and
unchanged bytes, restore it, and confirm consistency and live payload preservation.
Null and inactive API arguments are tested separately.

The test-only malloc wrapper compiles into the harness object only. It does not
change the production allocator or add a runtime test-control API. It proves
initialization failure handling and verifies that ordinary arena allocation/free
does not request further host allocations.

Executable tests cover default and explicit demo entrypoints, exact fragmentation
relationships, full recovery, deterministic repeated output, help, invalid
arguments and absence of filesystem output in an owned scratch directory. Each
executable subprocess has a five-second deadline; the C harness has a 30-second
deadline. Only synthetic data is used.

## Sanitizer and platform scope

ASan and UBSan are separate configurations. They cover the allocator harness and
actual demo executable. No sanitizer diagnostics occurred in those completed
local runs. ASan sees the backing allocation, not every internal suballocation
boundary; successful runs do not prove all memory defects absent. This is a
single-threaded project, so TSan is not applicable.

There are no third-party C runtime packages to vulnerability-audit. No fabricated
dependency audit is claimed. Reproduction needs a supported C compiler, Make,
Python and matching LLVM coverage tools.

The checked-in workflow runs clean-checkout normal/debug builds, tests, separate
sanitizers, coverage and the demo on Ubuntu 24.04. These local macOS results do
not substitute for a successful remote run; the exact published SHA and matching
Linux CI outcome are recorded by the subsequent release checkpoint. Hosted macOS
CI is not claimed.

## Learning status

Personal documentation review, code walkthrough and independently implemented
change remain pending. `arena_realloc` remains unimplemented.
