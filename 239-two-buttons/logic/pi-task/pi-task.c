#include "pi-task.h"

#include "systime/systime.h"

// At about 4.7 us per term on RP2040, 64 terms leave time for the other tasks.
#define PI_TERMS_PER_CALL 64

static pi_result_t result;
static uint64_t started;
static uint32_t count;
static uint32_t limit;
static double sum;

bool pi_task_start(uint32_t terms)
{
    if (!terms || result.state == PI_RUNNING) {
        return false;
    }
    result = (pi_result_t){.state = PI_RUNNING};
    started = systime_ms();
    count = 0;
    limit = terms;
    sum = 0.0;
    return true;
}

void pi_task_handle(void)
{
    if (result.state != PI_RUNNING) {
        return;
    }
    const uint32_t left = limit - count;
    const uint32_t end = count + (left < PI_TERMS_PER_CALL ? left : PI_TERMS_PER_CALL);
    for (; count < end; ++count) {
        const double term = 4.0 / (2.0 * count + 1.0);
        sum += (count & 1) ? -term : term;
    }
    if (count == limit) {
        result = (pi_result_t){.state = PI_READY, .value = sum,
                               .duration_ms = systime_ms() - started};
    }
}

pi_result_t pi_task_get_result(void)
{
    return result;
}
