# Arena architecture

## Storage and ownership

`include/arena.h` defines the public arena, status codes and statistics. `arena.c`
owns the allocation mechanism and invariant checks. `main.c` exercises it with a
portable deterministic fragmentation sequence. The executable does not accept
arbitrary memory addresses or allocation scripts.

Each arena owns one bounded host allocation from `malloc`. Its initial contents
are one header followed by one free payload. Header spans and payload capacities
are multiples of `_Alignof(max_align_t)`. Standard `malloc` alignment plus aligned
offsets therefore keeps each returned payload appropriately aligned.

```text
arena.memory
    |
    v
 [ header A ][ payload A ][ header B ][ payload B ][ header C ][ payload C ]
   capacity     aligned      free        aligned
   requested
   free flag
```

Private headers contain payload capacity, requested bytes and a free flag. The
header span can contain padding; it is rounded up independently of the struct
size. Header reads and writes use `memcpy`. The next header is derived from the
current offset, aligned header span and validated payload capacity. There is no
linked pointer that a malformed header could redirect to an arbitrary address.

Callers own the lifetime of each returned payload until `arena_free` or
`arena_destroy`. They may write only the requested bytes and must not edit arena
fields or headers, copy live arenas by value, use freed addresses or access the
allocator concurrently. Destruction invalidates every outstanding payload.

## Allocation and splitting

`arena_init` checks the inactive state, upper capacity bound and minimum usable
capacity, rounds capacity down, and obtains backing memory before changing the
arena object. A failed host allocation leaves the inactive object unchanged.

`arena_alloc` rejects zero, checks addition before rounding a request upward,
and validates the complete arena. It scans physical blocks from low to high
offset and chooses the first free payload with enough capacity. It splits only
when the remainder can hold a complete aligned header plus at least one alignment
unit of payload. A smaller remainder stays with the allocated block as internal
fragmentation. Exhaustion changes no metadata or existing bytes.

Allocating from the arena does not call host `malloc`; backing allocation occurs
only in initialization. Every request is bounded by the arena's maximum 1 MiB
backing region. Full validation before each mutation favors transparent
correctness checks over throughput.

## Freeing and coalescing

The free path validates the arena, then compares the supplied pointer for equality
against known payload addresses. It never reads through the supplied pointer or
subtracts/orders it against the backing pointer. Interior and unrelated pointers
cannot be accepted merely because their numerical address looks nearby.

An exact allocated block is marked free, its requested count becomes zero, and
a physical scan merges neighboring free blocks. A merge reclaims the intervening
header span as free payload capacity. Headers absorbed by coalescing are no
longer visited; their old payload addresses are invalid free targets.

Repeated frees are rejected, but the exact error depends on whether the header
survived (`ARENA_DOUBLE_FREE`) or was absorbed (`ARENA_INVALID`). A stale address
that has subsequently been reallocated cannot be distinguished from a valid
current pointer. The API has no allocation-generation handles.

## Invariants and checked accounting

Before reading a header, inspection verifies enough backing bytes remain. It
then checks nonzero aligned capacity, capacity within the remaining region,
valid flag values and consistent requested bytes. Physical spans must cover
the backing region exactly. No two adjacent blocks may both be free after an API
operation. Every live block has `0 < requested <= capacity`; free blocks have
requested size zero.

Statistics are derived by scanning, so no cached counter can silently diverge
from block metadata:

| Field | Meaning |
| --- | --- |
| `arena_bytes` | Rounded backing allocation size |
| `metadata_bytes` | Number of physical blocks × aligned header span |
| `requested_live` | Sum of requested live byte counts |
| `reserved_live` | Sum of allocated payload capacities, including internal waste |
| `free_bytes` | Sum of free payload capacities |
| `free_blocks` | Number of free physical blocks |
| `largest_free` | Largest request capacity currently available in one block |
| `allocations` | Number of live allocations |

The validated physical spans bound subsequent arithmetic by at most 1 MiB.
The conservation equation is
`metadata_bytes + reserved_live + free_bytes == arena_bytes`, with
`requested_live <= reserved_live`. A valid inactive arena has null memory and
zero capacity. Statistics require an active arena and preserve the output
argument on errors.

## Complexity and limitations

Allocation, free, statistics and validation are O(number of physical blocks).
The backing-size bound bounds traversal length; no user-controlled recursion is
used. The implementation is single-threaded and has no synchronization. It does
not replace `malloc`, promise over-aligned storage, return zeroed payloads or
implement reallocation. It cannot repair client memory corruption or validate
an arbitrarily forged public arena object.

The byte-pattern reference model and invariant tests complement ASan/UBSan.
Because the host sanitizer sees one backing allocation, it may not flag a write
that crosses an internal allocation boundary while remaining inside that backing
allocation. Passing sanitizers is therefore explicitly bounded evidence.
