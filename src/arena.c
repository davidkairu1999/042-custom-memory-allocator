#include "arena.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Headers remain private; traversal uses checked offsets, never caller pointers. */
typedef struct {
    size_t capacity;
    size_t requested;
    unsigned free;
} Block;

size_t arena_alignment(void)
{
    return _Alignof(max_align_t);
}

static int align_up(size_t value, size_t *result)
{
    size_t alignment = arena_alignment();
    size_t remainder = value % alignment;
    size_t padding = remainder == 0 ? 0 : alignment - remainder;
    if (value > SIZE_MAX - padding) return 0;
    *result = value + padding;
    return 1;
}

size_t arena_header_size(void)
{
    size_t result = 0;
    (void)align_up(sizeof(Block), &result);
    return result;
}

static Block read_block(const Arena *arena, size_t offset)
{
    Block block;
    memcpy(&block, arena->memory + offset, sizeof(block));
    return block;
}

static void write_block(Arena *arena, size_t offset, Block block)
{
    memcpy(arena->memory + offset, &block, sizeof(block));
}

/* Check each header's bounds before using it to locate the next header. */
static int inspect(const Arena *arena, ArenaStats *out)
{
    size_t header = arena_header_size(), alignment = arena_alignment();
    size_t offset = 0;
    unsigned previous_free = 0;
    ArenaStats stats = {0};
    if (arena == NULL || arena->memory == NULL ||
        arena->capacity > ARENA_MAX_BYTES || arena->capacity < header + alignment ||
        arena->capacity % alignment != 0) return 0;
    stats.arena_bytes = arena->capacity;
    while (offset < arena->capacity) {
        if (arena->capacity - offset < header) return 0;
        Block block = read_block(arena, offset);
        if (block.capacity == 0 || block.capacity % alignment != 0 ||
            block.capacity > arena->capacity - offset - header || block.free > 1)
            return 0;
        if (block.free) {
            if (block.requested != 0 || previous_free) return 0;
            stats.free_bytes += block.capacity;
            ++stats.free_blocks;
            if (block.capacity > stats.largest_free) stats.largest_free = block.capacity;
        } else {
            if (block.requested == 0 || block.requested > block.capacity) return 0;
            stats.requested_live += block.requested;
            stats.reserved_live += block.capacity;
            ++stats.allocations;
        }
        stats.metadata_bytes += header;
        previous_free = block.free;
        offset += header + block.capacity;
    }
    if (offset != arena->capacity ||
        stats.metadata_bytes + stats.reserved_live + stats.free_bytes != arena->capacity)
        return 0;
    if (out != NULL) *out = stats;
    return 1;
}

int arena_check(const Arena *arena)
{
    if (arena == NULL) return 0;
    if (arena->memory == NULL) return arena->capacity == 0;
    return inspect(arena, NULL);
}

ArenaResult arena_init(Arena *arena, size_t bytes)
{
    size_t alignment = arena_alignment(), header = arena_header_size();
    if (arena == NULL || arena->memory != NULL || arena->capacity != 0 ||
        bytes > ARENA_MAX_BYTES) return ARENA_INVALID;
    bytes -= bytes % alignment;
    if (bytes < header + alignment) return ARENA_INVALID;
    unsigned char *memory = malloc(bytes);
    if (memory == NULL) return ARENA_NO_MEMORY;
    arena->memory = memory;
    arena->capacity = bytes;
    Block initial = {bytes - header, 0, 1};
    write_block(arena, 0, initial);
    return ARENA_OK;
}

void *arena_alloc(Arena *arena, size_t requested)
{
    size_t required, header = arena_header_size();
    if (requested == 0 || !align_up(requested, &required) || !inspect(arena, NULL))
        return NULL;
    for (size_t offset = 0; offset < arena->capacity;) {
        Block block = read_block(arena, offset);
        if (block.free && block.capacity >= required) {
            size_t remainder = block.capacity - required;
            if (remainder >= header + arena_alignment()) {
                Block tail = {remainder - header, 0, 1};
                write_block(arena, offset + header + required, tail);
                block.capacity = required;
            }
            block.requested = requested;
            block.free = 0;
            write_block(arena, offset, block);
            return arena->memory + offset + header;
        }
        offset += header + block.capacity;
    }
    return NULL;
}

/* Called only after validating the complete arena and marking one block free. */
static void coalesce(Arena *arena)
{
    size_t header = arena_header_size();
    for (size_t offset = 0; offset < arena->capacity;) {
        Block block = read_block(arena, offset);
        size_t next_offset = offset + header + block.capacity;
        while (block.free && next_offset < arena->capacity) {
            Block next = read_block(arena, next_offset);
            if (!next.free) break;
            /* Validated neighboring spans lie within this bounded allocation. */
            block.capacity += header + next.capacity;
            write_block(arena, offset, block);
            next_offset = offset + header + block.capacity;
        }
        offset = next_offset;
    }
}

ArenaResult arena_free(Arena *arena, void *pointer)
{
    if (arena == NULL || arena->memory == NULL || pointer == NULL) return ARENA_INVALID;
    if (!inspect(arena, NULL)) return ARENA_CORRUPT;
    size_t header = arena_header_size();
    for (size_t offset = 0; offset < arena->capacity;) {
        Block block = read_block(arena, offset);
        /* Equality is defined even for pointers from unrelated allocations. */
        if ((void *)(arena->memory + offset + header) == pointer) {
            if (block.free) return ARENA_DOUBLE_FREE;
            block.requested = 0;
            block.free = 1;
            write_block(arena, offset, block);
            coalesce(arena);
            return ARENA_OK;
        }
        offset += header + block.capacity;
    }
    return ARENA_INVALID;
}

ArenaResult arena_stats(const Arena *arena, ArenaStats *out)
{
    if (arena == NULL || out == NULL || arena->memory == NULL) return ARENA_INVALID;
    return inspect(arena, out) ? ARENA_OK : ARENA_CORRUPT;
}

void arena_destroy(Arena *arena)
{
    if (arena == NULL) return;
    free(arena->memory);
    arena->memory = NULL;
    arena->capacity = 0;
}
