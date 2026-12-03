#ifndef PROJECT100_ARENA_FAULTS_H
#define PROJECT100_ARENA_FAULTS_H
#include <stddef.h>
#include <stdlib.h>
void arena_fault_reset(void);
void arena_fault_fail_next_malloc(void);
size_t arena_fault_malloc_calls(void);
void *arena_test_malloc(size_t size);
#ifdef P100_FAULT_WRAP
#define malloc arena_test_malloc
#endif
#endif
