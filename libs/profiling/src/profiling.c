#include "profiling/profiling.h"

#include "systime/systime.h"

#if PROFILING_ENABLED
enum { MAX_STOPWATCHES = 16 };

static profiling_result_t results[MAX_STOPWATCHES];
static uint64_t started[MAX_STOPWATCHES];
#endif

void profiling_stopwatch_init(unsigned index, const char *name)
{
#if PROFILING_ENABLED
    if (index < MAX_STOPWATCHES) {
        results[index].name = name;
    }
#else
    (void)index;
    (void)name;
#endif
}

bool profiling_get(unsigned index, profiling_result_t *result)
{
#if PROFILING_ENABLED
    if (index >= MAX_STOPWATCHES) {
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
    for (unsigned i = 0; i < MAX_STOPWATCHES; ++i) {
        results[i] = (profiling_result_t){.name = results[i].name};
    }
#endif
}

#if PROFILING_ENABLED
void profiling_start(unsigned index)
{
    if (index < MAX_STOPWATCHES) {
        started[index] = systime_us();
    }
}

void profiling_stop(unsigned index)
{
    if (index >= MAX_STOPWATCHES) {
        return;
    }
    const uint32_t elapsed = (uint32_t)(systime_us() - started[index]);
    profiling_result_t *result = &results[index];
    ++result->count;
    result->total_us += elapsed;
    if (elapsed > result->max_us) {
        result->max_us = elapsed;
    }
}
#endif
