#ifndef PROJECT100_ARENA_H
#define PROJECT100_ARENA_H

#include <stddef.h>

#define ARENA_MAX_BYTES (1024U * 1024U)

/* Initialize to {0}. Fields belong to the allocator; callers must not edit them. */
typedef struct {
    unsigned char *memory;
    size_t capacity;
} Arena;

typedef enum {
    ARENA_OK = 0,
    ARENA_INVALID = 1,
    ARENA_DOUBLE_FREE = 2,
    ARENA_CORRUPT = 3,
    ARENA_NO_MEMORY = 4
} ArenaResult;

typedef struct {
    size_t arena_bytes;
    size_t metadata_bytes;
    size_t requested_live;
    size_t reserved_live;
    size_t free_bytes;
    size_t free_blocks;
    size_t largest_free;
    size_t allocations;
} ArenaStats;

size_t arena_alignment(void);
size_t arena_header_size(void);
ArenaResult arena_init(Arena *arena, size_t bytes);
void *arena_alloc(Arena *arena, size_t requested);
ArenaResult arena_free(Arena *arena, void *pointer);
void arena_destroy(Arena *arena);
ArenaResult arena_stats(const Arena *arena, ArenaStats *out);
/* A zero-initialized/destroyed arena is a valid inactive state. */
int arena_check(const Arena *arena);

#endif
