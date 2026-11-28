#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifndef PROFILING_ENABLED
#define PROFILING_ENABLED 1
#endif

typedef struct {
    const char *name;
    uint32_t count;
    uint64_t total_us;
    uint32_t max_us;
} profiling_result_t;

void profiling_stopwatch_init(unsigned index, const char *name);
bool profiling_get(unsigned index, profiling_result_t *result);
void profiling_reset(void);

#if PROFILING_ENABLED
void profiling_start(unsigned index);
void profiling_stop(unsigned index);
#else
#define profiling_start(index) ((void)(index))
#define profiling_stop(index) ((void)(index))
#endif
