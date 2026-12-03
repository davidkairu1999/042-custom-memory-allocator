# Learning guide

Personal documentation review, source walkthrough and independently implemented
change remain pending. The application being implemented is not evidence of
personal mastery.

## Read in this order

1. `include/arena.h`: identify the ownership contract, limits, statuses and stats.
2. `arena_alignment`, `align_up`, `arena_header_size`, and `arena_init`: trace how
   the first free block is created and how overflow is avoided.
3. `inspect`: draw the block walk and prove that every read remains in bounds.
4. `arena_alloc`: trace first fit, split thresholds and an unsuccessful request.
5. `arena_free` and `coalesce`: trace equality validation and both-neighbor merges.
6. `src/main.c`, directed tests and randomized tests: connect an invariant with
   observed output and executable evidence.

## Concepts in plain language

**An arena reserves a region before subdividing it.** The host allocator owns the
outer region; this project's allocator decides how pieces inside it are used.
Calling `arena_free` makes a piece reusable inside the arena. Only destruction
returns the whole backing allocation to the host.

**Alignment constrains starting addresses.** A payload must start at a suitable
boundary for its type. Rounding header spans and payload capacities to the same
alignment keeps later payload starts aligned as blocks split.

**Requested and reserved sizes differ.** Asking for one byte can reserve an
alignment-sized payload. A tiny leftover region may also be kept with the
allocation because it cannot hold another header and useful payload.

**Fragmentation has two forms.** Internal fragmentation is unused capacity inside
allocated payloads. External fragmentation is free capacity separated by live
allocations. A large request can fail even when total free bytes exceed its size.

**Coalescing reclaims headers.** Merging adjacent free blocks removes a boundary,
so the former header bytes become usable free payload too. Total free capacity
can increase by more than the newly freed allocation's capacity.

**A pointer alone has no generation.** Equality can reject an interior address,
but a pointer saved from an old allocation might equal a new allocation at the
same location. Avoiding use-after-free remains the caller's responsibility.

## Prediction exercises

- Using `arena_alignment()` and `arena_header_size()` on your machine, predict
  the smallest accepted arena capacity.
- Request one byte. Predict requested versus reserved bytes and all conservation
  terms before running the test.
- Predict whether a remainder of exactly one header span can split. Repeat with
  a header span plus one alignment unit.
- Draw four equal allocations. Free the first and third, then predict whether a
  request larger than either hole succeeds. Predict the change after freeing the
  intervening second allocation.
- Predict whether freeing a coalesced-away payload address returns invalid or
  double-free, and explain why both indicate rejection.
- Predict how rounding a capacity downward changes the statistics.

## Debugging exercises

- Set a debugger breakpoint after splitting and inspect both headers and the
  conservation equation without dereferencing an arbitrary address.
- Temporarily disable coalescing in a learner branch. Identify the first
  invariant failure and restore the code before keeping the change.
- Trace the injected initialization failure test. Explain why a failed host
  allocation must not change the arena object.
- Follow one fixed-seed randomized run and find an operation that fails due to
  fragmentation. Verify all still-live byte patterns remain unchanged.
- Read measured branch coverage. Explain which remaining error branches need
  deliberate corruption or a host-output failure rather than ordinary use.
- Describe an internal out-of-bounds write that ASan might miss because it stays
  within the arena's single backing allocation. Explain what the pattern tests
  can detect and what they still cannot prove.

## Interview questions

1. What makes first-fit allocation different from best-fit allocation?
2. Why check arithmetic before rounding a size upward?
3. Why is comparing unrelated pointers for ordering unsuitable for free validation?
4. Why is pointer equality insufficient to detect every stale-pointer error?
5. When is a split useful, and when must a block remain unsplit?
6. Which invariant detects a missing coalescing operation?
7. Why does the allocator's host memory remain allocated after freeing all slots?
8. What would synchronization need to protect before supporting multiple threads?
9. Why does an arena's total free byte count not guarantee a successful request?
10. What can sanitizer-clean tests establish, and what do they leave uncertain?

## Reserved independent challenge — unimplemented

Implement `arena_realloc`. Specify null-pointer and zero-size behavior, in-place
shrink/growth, alignment, copy length and allocation-failure semantics before
coding. Preserve the old allocation and its contents if growth fails. Add tests
for every boundary, moved and unmoved allocations, overlap-safe behavior where
relevant, invariant preservation and injected failure. This feature is
deliberately absent from the supplied implementation.
