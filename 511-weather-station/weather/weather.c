#include "weather/weather.h"

#include "bme280-driver.h"

enum { POLL_PERIOD_MS = 1000 };

static bme280_t *device;
static const time_pif_t *clock_source;
static uint64_t next_poll_ms;
static weather_sample_t latest;
static bool available;

static weather_sample_t to_weather_sample(const bme280_sample_t *raw)
{
    bool negative = raw->temperature_centi_c < 0;
    uint32_t centi = (uint32_t)raw->temperature_centi_c;
    uint32_t deci = ((negative ? 0u - centi : centi) + 5u) / 10u;

    return (weather_sample_t){
        .temperature_deci_c = negative ? -(int32_t)deci : (int32_t)deci,
        .pressure_mm_hg = (raw->pressure_pa * 1000u + 66661u) / 133322u,
        .humidity_deci_pct = raw->humidity_milli_pct / 100u + (raw->humidity_milli_pct % 100u >= 50u),
    };
}

void weather_init(bme280_t *sensor, const time_pif_t *time)
{
    device = sensor;
    clock_source = time;
    next_poll_ms = time->now_ms(time->context);
    available = false;
}

bool weather_poll(void)
{
    const uint64_t now = clock_source->now_ms(clock_source->context);
    if (now < next_poll_ms) {
        return false;
    }
    next_poll_ms = now + POLL_PERIOD_MS;

    bme280_status_t status = device->ready ? BME280_OK : bme280_init(device);
    bme280_sample_t raw;
    if (status == BME280_OK) {
        status = bme280_measure(device, &raw);
    }
    if (status != BME280_OK) {
        const bool changed = available;
        available = false;
        device->ready = false;
        return changed;
    }

    const weather_sample_t sample = to_weather_sample(&raw);
    const bool changed = !available ||
                         latest.temperature_deci_c != sample.temperature_deci_c ||
                         latest.pressure_mm_hg != sample.pressure_mm_hg ||
                         latest.humidity_deci_pct != sample.humidity_deci_pct;
    latest = sample;
    available = true;
    return changed;
}

const weather_sample_t *weather_latest(void)
{
    return available ? &latest : NULL;
}
