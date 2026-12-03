#include "arena.h"
#include "faults.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static size_t assertions, cases;
#define CHECK(expr) do { ++assertions; if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

static ArenaStats stats(const Arena *arena)
{
    ArenaStats result;
    CHECK(arena_stats(arena, &result) == ARENA_OK);
    CHECK(arena_check(arena) == 1);
    CHECK(result.reserved_live + result.free_bytes + result.metadata_bytes == result.arena_bytes);
    CHECK(result.requested_live <= result.reserved_live);
    CHECK(result.largest_free <= result.free_bytes);
    return result;
}

static void same_stats(ArenaStats left, ArenaStats right)
{
    CHECK(left.arena_bytes == right.arena_bytes);
    CHECK(left.metadata_bytes == right.metadata_bytes);
    CHECK(left.requested_live == right.requested_live);
    CHECK(left.reserved_live == right.reserved_live);
    CHECK(left.free_bytes == right.free_bytes);
    CHECK(left.free_blocks == right.free_blocks);
    CHECK(left.largest_free == right.largest_free);
    CHECK(left.allocations == right.allocations);
}

static void initialization(void)
{
    Arena arena = {0};
    CHECK(arena_check(&arena) == 1);
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    ArenaStats initial = stats(&arena);
    CHECK(initial.allocations == 0);
    CHECK(initial.requested_live == 0);
    CHECK(initial.reserved_live == 0);
    CHECK(initial.free_blocks == 1);
    CHECK(initial.metadata_bytes == arena_header_size());
    CHECK(initial.free_bytes == initial.largest_free);
    CHECK(initial.arena_bytes == arena.capacity);
    arena_destroy(&arena);
    CHECK(arena.memory == NULL && arena.capacity == 0);
    CHECK(arena_check(&arena) == 1);
    arena_destroy(&arena);
    CHECK(arena_check(&arena) == 1);
}

static void invalid_initialization(void)
{
    const size_t invalid[] = {0, 1, SIZE_MAX, (size_t)ARENA_MAX_BYTES + 1};
    Arena arena = {0};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        CHECK(arena_init(&arena, invalid[i]) == ARENA_INVALID);
        CHECK(arena.memory == NULL && arena.capacity == 0);
        CHECK(arena_check(&arena) == 1);
    }
    size_t alignment = arena_alignment();
    CHECK(alignment >= _Alignof(max_align_t));
    CHECK(arena_init(&arena, 4096 + alignment - 1) == ARENA_OK);
    CHECK(arena.capacity == (4096 + alignment - 1) / alignment * alignment);
    ArenaStats before = stats(&arena);
    unsigned char *original = arena.memory;
    CHECK(arena_init(&arena, 8192) == ARENA_INVALID);
    CHECK(arena.memory == original);
    same_stats(before, stats(&arena));
    arena_destroy(&arena);
}

static void injected_initialization_failure(void)
{
    Arena arena = {0};
    arena_fault_reset();
    arena_fault_fail_next_malloc();
    CHECK(arena_init(&arena, 4096) == ARENA_NO_MEMORY);
    CHECK(arena.memory == NULL && arena.capacity == 0);
    CHECK(arena_check(&arena) == 1);
    CHECK(arena_fault_malloc_calls() == 1);
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    CHECK(arena_fault_malloc_calls() == 2);
    void *allocation = arena_alloc(&arena, 64);
    CHECK(allocation != NULL);
    CHECK(arena_free(&arena, allocation) == ARENA_OK);
    CHECK(arena_fault_malloc_calls() == 2);
    arena_destroy(&arena);
    arena_fault_reset();
}

static void alignment_and_ownership(void)
{
    Arena arena = {0};
    void *pointers[32];
    CHECK(arena_init(&arena, 8192) == ARENA_OK);
    size_t requested = 0;
    for (size_t i = 0; i < 32; ++i) {
        pointers[i] = arena_alloc(&arena, i + 1);
        CHECK(pointers[i] != NULL);
        CHECK((uintptr_t)pointers[i] % arena_alignment() == 0);
        CHECK((uintptr_t)pointers[i] % _Alignof(max_align_t) == 0);
        memset(pointers[i], (int)i, i + 1);
        requested += i + 1;
        CHECK(stats(&arena).requested_live == requested);
    }
    CHECK(stats(&arena).allocations == 32);
    for (size_t i = 0; i < 32; ++i) {
        unsigned char expected[32];
        memset(expected, (int)i, i + 1);
        CHECK(memcmp(pointers[i], expected, i + 1) == 0);
        CHECK(arena_free(&arena, pointers[i]) == ARENA_OK);
    }
    CHECK(stats(&arena).free_blocks == 1);
    arena_destroy(&arena);
}

static void first_fit_and_splitting(void)
{
    Arena arena = {0};
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    ArenaStats initial = stats(&arena);
    void *first = arena_alloc(&arena, 128);
    void *middle = arena_alloc(&arena, 64);
    void *last = arena_alloc(&arena, 128);
    CHECK(first != NULL && middle != NULL && last != NULL);
    CHECK(stats(&arena).metadata_bytes > initial.metadata_bytes);
    CHECK(arena_free(&arena, first) == ARENA_OK);
    CHECK(arena_free(&arena, last) == ARENA_OK);
    void *replacement = arena_alloc(&arena, 32);
    CHECK(replacement == first);
    CHECK(stats(&arena).requested_live == 96);
    CHECK(arena_free(&arena, replacement) == ARENA_OK);
    CHECK(arena_free(&arena, middle) == ARENA_OK);
    same_stats(initial, stats(&arena));
    arena_destroy(&arena);
}

static void coalescing_both_directions(void)
{
    Arena arena = {0};
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    ArenaStats initial = stats(&arena);
    void *first = arena_alloc(&arena, 64);
    void *middle = arena_alloc(&arena, 64);
    void *last = arena_alloc(&arena, 64);
    CHECK(first != NULL && middle != NULL && last != NULL);
    CHECK(arena_free(&arena, first) == ARENA_OK);
    CHECK(stats(&arena).free_blocks == 2);
    CHECK(arena_free(&arena, last) == ARENA_OK);
    CHECK(stats(&arena).free_blocks == 2);
    CHECK(arena_free(&arena, middle) == ARENA_OK);
    same_stats(initial, stats(&arena));
    arena_destroy(&arena);
}

static void exact_fit_and_unsplittable_tail(void)
{
    Arena arena = {0};
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    ArenaStats initial = stats(&arena);
    void *whole = arena_alloc(&arena, initial.largest_free);
    CHECK(whole != NULL);
    CHECK(stats(&arena).free_blocks == 0);
    CHECK(arena_alloc(&arena, 1) == NULL);
    CHECK(arena_free(&arena, whole) == ARENA_OK);
    same_stats(initial, stats(&arena));
    size_t request = initial.largest_free - arena_alignment();
    whole = arena_alloc(&arena, request);
    CHECK(whole != NULL);
    ArenaStats used = stats(&arena);
    CHECK(used.requested_live == request);
    CHECK(used.reserved_live == initial.largest_free);
    CHECK(used.free_blocks == 0);
    CHECK(arena_free(&arena, whole) == ARENA_OK);
    same_stats(initial, stats(&arena));
    arena_destroy(&arena);
}

static void exhaustion_and_recovery(void)
{
    Arena arena = {0};
    void *pointers[512];
    size_t count = 0;
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    ArenaStats initial = stats(&arena);
    for (;;) {
        void *pointer = arena_alloc(&arena, 1);
        if (pointer == NULL) break;
        CHECK(count < sizeof(pointers) / sizeof(pointers[0]));
        pointers[count++] = pointer;
        *(unsigned char *)pointer = (unsigned char)count;
    }
    CHECK(count > 1);
    ArenaStats exhausted = stats(&arena);
    CHECK(exhausted.allocations == count);
    CHECK(exhausted.requested_live == count);
    CHECK(arena_alloc(&arena, 1) == NULL);
    same_stats(exhausted, stats(&arena));
    for (size_t i = count; i > 0; --i) {
        CHECK(*(unsigned char *)pointers[i - 1] == (unsigned char)i);
        CHECK(arena_free(&arena, pointers[i - 1]) == ARENA_OK);
    }
    same_stats(initial, stats(&arena));
    arena_destroy(&arena);
}

static void invalid_frees_preserve_state(void)
{
    Arena arena = {0}, other = {0};
    int external = 42;
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    CHECK(arena_init(&other, 4096) == ARENA_OK);
    unsigned char *allocation = arena_alloc(&arena, 64);
    void *foreign = arena_alloc(&other, 64);
    CHECK(allocation != NULL && foreign != NULL);
    memset(allocation, 0x42, 64);
    ArenaStats before = stats(&arena);
    void *invalid[] = {NULL, &external, allocation + 1, allocation + 64,
        arena.memory, arena.memory + arena.capacity, foreign, (void *)(uintptr_t)1};
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        CHECK(arena_free(&arena, invalid[i]) == ARENA_INVALID);
        same_stats(before, stats(&arena));
        unsigned char expected[64]; memset(expected, 0x42, sizeof(expected));
        CHECK(memcmp(allocation, expected, sizeof(expected)) == 0);
    }
    CHECK(arena_free(&arena, allocation) == ARENA_OK);
    before = stats(&arena);
    CHECK(arena_free(&arena, allocation) == ARENA_DOUBLE_FREE);
    same_stats(before, stats(&arena));
    CHECK(arena_free(&other, foreign) == ARENA_OK);
    arena_destroy(&other);
    arena_destroy(&arena);
}

static void size_failures_preserve_live_bytes(void)
{
    Arena arena = {0};
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    unsigned char *allocation = arena_alloc(&arena, 64);
    CHECK(allocation != NULL);
    unsigned char expected[64]; memset(expected, 0xA5, sizeof(expected));
    memcpy(allocation, expected, sizeof(expected));
    ArenaStats before = stats(&arena);
    const size_t sizes[] = {0, SIZE_MAX, SIZE_MAX - arena_alignment() + 1,
        ARENA_MAX_BYTES, before.largest_free + 1};
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
        CHECK(arena_alloc(&arena, sizes[i]) == NULL);
        same_stats(before, stats(&arena));
        CHECK(memcmp(allocation, expected, sizeof(expected)) == 0);
    }
    CHECK(arena_free(&arena, allocation) == ARENA_OK);
    arena_destroy(&arena);
}

typedef struct { unsigned char *pointer; size_t length; unsigned char bytes[256]; } Slot;
static uint32_t next_random(uint32_t *state)
{
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}

static void shadow_check(const Arena *arena, const Slot slots[64])
{
    size_t requested = 0, allocations = 0;
    for (size_t i = 0; i < 64; ++i) {
        if (slots[i].pointer == NULL) continue;
        ++allocations; requested += slots[i].length;
        CHECK(memcmp(slots[i].pointer, slots[i].bytes, slots[i].length) == 0);
        CHECK((uintptr_t)slots[i].pointer % arena_alignment() == 0);
        for (size_t j = i + 1; j < 64; ++j) {
            if (slots[j].pointer == NULL) continue;
            uintptr_t left = (uintptr_t)slots[i].pointer, right = (uintptr_t)slots[j].pointer;
            CHECK(left + slots[i].length <= right || right + slots[j].length <= left);
        }
    }
    ArenaStats measured = stats(arena);
    CHECK(measured.requested_live == requested);
    CHECK(measured.allocations == allocations);
}

static void randomized_shadow_model(void)
{
    Arena arena = {0};
    Slot slots[64] = {0};
    uint32_t random = UINT32_C(0x420042);
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    ArenaStats initial = stats(&arena);
    for (size_t operation = 0; operation < 2000; ++operation) {
        size_t index = (next_random(&random) >> 16) % 64;
        Slot *slot = &slots[index];
        if (slot->pointer != NULL) {
            CHECK(arena_free(&arena, slot->pointer) == ARENA_OK);
            slot->pointer = NULL;
        } else {
            size_t length = 1 + (next_random(&random) >> 16) % sizeof(slot->bytes);
            ArenaStats before = stats(&arena);
            slot->pointer = arena_alloc(&arena, length);
            if (slot->pointer == NULL) same_stats(before, stats(&arena));
            else {
                slot->length = length;
                memset(slot->bytes, (int)(operation % 256), length);
                memcpy(slot->pointer, slot->bytes, length);
            }
        }
        shadow_check(&arena, slots);
    }
    for (size_t i = 0; i < 64; ++i)
        if (slots[i].pointer != NULL) CHECK(arena_free(&arena, slots[i].pointer) == ARENA_OK);
    same_stats(initial, stats(&arena));
    arena_destroy(&arena);
}

static void maximum_arena(void)
{
    Arena arena = {0};
    CHECK(arena_init(&arena, ARENA_MAX_BYTES) == ARENA_OK);
    ArenaStats initial = stats(&arena);
    CHECK(initial.arena_bytes == ARENA_MAX_BYTES);
    void *allocation = arena_alloc(&arena, initial.largest_free);
    CHECK(allocation != NULL);
    memset(allocation, 0x6A, initial.largest_free);
    CHECK(stats(&arena).free_bytes == 0);
    CHECK(arena_free(&arena, allocation) == ARENA_OK);
    same_stats(initial, stats(&arena));
    arena_destroy(&arena);
}

static void null_and_inactive_arguments(void)
{
    Arena arena = {0};
    ArenaStats measured;
    int external = 1;
    CHECK(arena_init(NULL, 4096) == ARENA_INVALID);
    CHECK(arena_alloc(NULL, 1) == NULL);
    CHECK(arena_free(NULL, &external) == ARENA_INVALID);
    CHECK(arena_stats(NULL, &measured) == ARENA_INVALID);
    CHECK(arena_check(NULL) == 0);
    arena_destroy(NULL);
    CHECK(arena_alloc(&arena, 1) == NULL);
    CHECK(arena_free(&arena, &external) == ARENA_INVALID);
    CHECK(arena_stats(&arena, &measured) == ARENA_INVALID);
    CHECK(arena_check(&arena) == 1);
    CHECK(arena_init(&arena, 4096) == ARENA_OK);
    CHECK(arena_stats(&arena, NULL) == ARENA_INVALID);
    CHECK(arena_check(&arena) == 1);
    arena_destroy(&arena);
}

static void corrupted_owned_header_is_rejected(void)
{
    Arena arena = {0};
    unsigned char saved_header[128], corrupted[4096], expected[64];
    CHECK(arena_init(&arena, sizeof(corrupted)) == ARENA_OK);
    unsigned char *allocation = arena_alloc(&arena, sizeof(expected));
    CHECK(allocation != NULL);
    memset(expected, 0x73, sizeof(expected));
    memcpy(allocation, expected, sizeof(expected));
    ArenaStats before = stats(&arena), ignored;
    size_t header = arena_header_size();
    CHECK(header <= sizeof(saved_header));
    memcpy(saved_header, arena.memory, header);
    /* Simulate an overwrite only within this test's owned allocator metadata. */
    memset(arena.memory, 0, header);
    memcpy(corrupted, arena.memory, arena.capacity);
    CHECK(arena_check(&arena) == 0);
    CHECK(arena_alloc(&arena, 1) == NULL);
    CHECK(arena_free(&arena, allocation) == ARENA_CORRUPT);
    CHECK(arena_stats(&arena, &ignored) == ARENA_CORRUPT);
    CHECK(memcmp(arena.memory, corrupted, arena.capacity) == 0);
    memcpy(arena.memory, saved_header, header);
    same_stats(before, stats(&arena));
    CHECK(memcmp(allocation, expected, sizeof(expected)) == 0);
    CHECK(arena_free(&arena, allocation) == ARENA_OK);
    /* Cleanup owns the backing allocation even when its metadata is corrupt. */
    memset(arena.memory, 0, header);
    arena_destroy(&arena);
    CHECK(arena.memory == NULL && arena.capacity == 0);
    CHECK(arena_check(&arena) == 1);
}

static void run_case(const char *name, void (*test)(void))
{
    test(); ++cases;
    printf("case %zu: %s passed\n", cases, name);
}

int main(void)
{
    run_case("initialization and destroy", initialization);
    run_case("initialization bounds and reinitialization", invalid_initialization);
    run_case("injected initialization allocation failure", injected_initialization_failure);
    run_case("alignment and ownership", alignment_and_ownership);
    run_case("first fit and splitting", first_fit_and_splitting);
    run_case("coalescing both directions", coalescing_both_directions);
    run_case("exact fit and unsplittable tail", exact_fit_and_unsplittable_tail);
    run_case("exhaustion and recovery", exhaustion_and_recovery);
    run_case("invalid frees preserve state", invalid_frees_preserve_state);
    run_case("size failures preserve live bytes", size_failures_preserve_live_bytes);
    run_case("2000 seeded shadow-model operations", randomized_shadow_model);
    run_case("maximum arena", maximum_arena);
    run_case("null and inactive arguments", null_and_inactive_arguments);
    run_case("corrupted owned header rejects mutations", corrupted_owned_header_is_rejected);
    printf("allocator unit cases: %zu passed; assertions: %zu passed\n", cases, assertions);
    return 0;
}
