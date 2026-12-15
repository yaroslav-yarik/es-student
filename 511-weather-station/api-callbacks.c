#include "api/api-commands.h"
#include "api-parser/api-parser.h"
#include "clock/clock.h"
#include "weather/weather.h"

#include <inttypes.h>
#include <stdio.h>

static void version(const command_t *command)
{
    puts(command->argc == 0 ? "OK 511-weather-station" : "ERR_ARGS");
}

static void measure(const command_t *command)
{
    if (command->argc != 0) {
        puts("ERR_ARGS");
        return;
    }
    const weather_sample_t *sample = weather_latest();
    if (sample == NULL) {
        puts("ERR_SENSOR");
        return;
    }

    const int32_t temperature = sample->temperature_deci_c;
    const uint32_t magnitude = temperature < 0 ? 0u - (uint32_t)temperature : (uint32_t)temperature;
    const uint32_t humidity = sample->humidity_deci_pct;
    printf("OK %s%" PRIu32 ".%" PRIu32 " C, %" PRIu32 " mm Hg, %" PRIu32 ".%" PRIu32 " %%RH\n",
           temperature < 0 ? "-" : "", magnitude / 10u, magnitude % 10u,
           sample->pressure_mm_hg, humidity / 10u, humidity % 10u);
}

static void time_set(const command_t *command)
{
    clock_datetime_t date;
    puts(api_parse_datetime(command, &date) && clock_set(&date) ? "OK" : "ERR_ARGS");
}

const api_command_t api_commands[] = {
    {"version", "show firmware name", version},
    {"measure", "show last temperature, pressure and humidity", measure},
    {"time_set", "set date and time YYYY-MM-DD HH:MM:SS", time_set},
};

const uint32_t api_command_count = sizeof api_commands / sizeof api_commands[0];
