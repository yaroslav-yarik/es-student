#include "telemetry-task.h"

#include "platform/platform.h"
#include "systime/systime.h"

static telemetry_state_t state;
static telemetry_task_callback_t report;
static uint32_t period_ms;
static uint64_t previous;

void telemetry_task_init(telemetry_task_callback_t on_record)
{
    report = on_record;
    state = TELEMETRY_STATE_IDLE;
    period_ms = 0;
}

bool telemetry_task_start(uint32_t requested_period_ms)
{
    if (requested_period_ms < 10) {
        return false;
    }
    period_ms = requested_period_ms;
    previous = systime_us() - (uint64_t)period_ms * 1000;
    state = TELEMETRY_STATE_RUN;
    return true;
}

void telemetry_task_stop(void)
{
    state = TELEMETRY_STATE_IDLE;
}

void telemetry_task_handle(void)
{
    if (state == TELEMETRY_STATE_RUN &&
        systime_period_elapsed(&previous, (uint64_t)period_ms * 1000)) {
        const telemetry_record_t record = {
            .time_us = systime_us(),
            .voltage_v = platform_voltage_read(),
            .temp_c = platform_temp_read(),
        };
        if (report) {
            report(&record);
        }
    }
}

telemetry_state_t telemetry_task_get_state(void)
{
    return state;
}

uint32_t telemetry_task_get_period_ms(void)
{
    return period_ms;
}
