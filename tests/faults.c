#include "faults.h"
#include <errno.h>

static size_t calls;
static int fail_next;

void arena_fault_reset(void) { calls = 0; fail_next = 0; }
void arena_fault_fail_next_malloc(void) { fail_next = 1; }
size_t arena_fault_malloc_calls(void) { return calls; }
void *arena_test_malloc(size_t size)
{
    ++calls;
    if (fail_next) { fail_next = 0; errno = ENOMEM; return NULL; }
    return malloc(size);
}
