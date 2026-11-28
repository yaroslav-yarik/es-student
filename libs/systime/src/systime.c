#include "systime/systime.h"

#include "pico/time.h"

uint64_t systime_us(void)
{
    return time_us_64();
}

uint64_t systime_ms(void)
{
    return systime_us() / 1000;
}

static bool period_elapsed(uint64_t *previous, uint64_t period)
{
    if (period == 0 || systime_us() - *previous < period) {
        return false;
    }
    *previous += period;
    return true;
}

bool systime_period_elapsed(uint64_t *previous, uint64_t period)
{
    return period_elapsed(previous, period);
}
