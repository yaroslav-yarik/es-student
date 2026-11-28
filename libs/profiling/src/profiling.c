#include "profiling/profiling.h"

#include "systime/systime.h"

#if PROFILING_ENABLED
static profiling_result_t results[5];
static uint64_t started[5];
#endif

void profiling_stopwatch_init(unsigned index, const char *name)
{
#if PROFILING_ENABLED
    results[index].name = name;
#else
    (void)index;
    (void)name;
#endif
}

bool profiling_get(unsigned index, profiling_result_t *result)
{
#if PROFILING_ENABLED
    if (index >= sizeof results / sizeof results[0]) {
        return false;
    }
    *result = results[index];
    return result->name != 0;
#else
    (void)index;
    (void)result;
    return false;
#endif
}

void profiling_reset(void)
{
#if PROFILING_ENABLED
    for (unsigned i = 0; i < sizeof results / sizeof results[0]; ++i) {
        results[i] = (profiling_result_t){.name = results[i].name};
    }
#endif
}

#if PROFILING_ENABLED
void profiling_start(unsigned index)
{
    started[index] = systime_us();
}

void profiling_stop(unsigned index)
{
    const uint32_t elapsed = (uint32_t)(systime_us() - started[index]);
    profiling_result_t *result = &results[index];
    ++result->count;
    result->total_us += elapsed;
    if (elapsed > result->max_us) {
        result->max_us = elapsed;
    }
}
#endif
