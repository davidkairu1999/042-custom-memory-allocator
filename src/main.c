#include "arena.h"

#include <stdio.h>
#include <string.h>

static int show(const char *label, const Arena *arena)
{
    ArenaStats stats;
    if (arena_stats(arena, &stats) != ARENA_OK) return 0;
    printf("%s: requested=%zu reserved=%zu free=%zu blocks=%zu largest=%zu invariant=%s\n",
           label, stats.requested_live, stats.reserved_live, stats.free_bytes,
           stats.free_blocks, stats.largest_free, arena_check(arena) ? "ok" : "FAILED");
    return 1;
}

static int demo(void)
{
    Arena arena = {0};
    size_t unit = arena_alignment(), header = arena_header_size();
    /* Exactly four equal payload blocks: portable across alignment/layout sizes. */
    size_t payload = 8 * unit, bytes = 4 * (header + payload);
    if (arena_init(&arena, bytes) != ARENA_OK) {
        fputs("arena initialization failed\n", stderr);
        return 1;
    }
    printf("arena-demo: backing=%zu alignment=%zu header=%zu\n", bytes, unit, header);
    void *a = arena_alloc(&arena, payload);
    void *b = arena_alloc(&arena, payload);
    void *c = arena_alloc(&arena, payload);
    void *d = arena_alloc(&arena, payload);
    if (a == NULL || b == NULL || c == NULL || d == NULL || !show("full", &arena)) goto fail;
    if (arena_free(&arena, a) != ARENA_OK || arena_free(&arena, c) != ARENA_OK ||
        !show("fragmented", &arena)) goto fail;
    size_t request = payload + unit;
    void *large = arena_alloc(&arena, request);
    printf("request=%zu with separated holes: %s\n", request, large == NULL ? "refused" : "unexpected success");
    if (large != NULL || arena_free(&arena, b) != ARENA_OK || !show("coalesced", &arena)) goto fail;
    large = arena_alloc(&arena, request);
    printf("same request after coalescing: %s\n", large != NULL ? "allocated" : "FAILED");
    if (large == NULL || arena_free(&arena, large) != ARENA_OK ||
        arena_free(&arena, d) != ARENA_OK || !show("recovered", &arena)) goto fail;
    arena_destroy(&arena);
    return 0;
fail:
    fputs("demonstration invariant failed\n", stderr);
    arena_destroy(&arena);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        puts("usage: arena-demo [--demo | --help]\n"
             "Runs a bounded synthetic first-fit fragmentation demonstration.");
        return 0;
    }
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "--demo") == 0)) return demo();
    fputs("usage: arena-demo [--demo | --help]\n", stderr);
    return 2;
}
