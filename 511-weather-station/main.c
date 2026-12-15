#include "api/api.h"
#include "clock/clock.h"
#include "middleware/middleware.h"
#include "platform/platform.h"
#include "stdio-text-protocol/stdio-text-protocol.h"
#include "ui/ui.h"
#include "weather/weather.h"

#include <stdio.h>
#include <string.h>

static void update_clock(const ui_t *screen, const time_pif_t *time)
{
    static uint64_t next_poll_ms;
    static char last_date[24];
    static char last_time[16];

    const uint64_t now = time->now_ms(time->context);
    if (now < next_poll_ms) {
        return;
    }
    next_poll_ms = now + 100;

    clock_datetime_t current;
    if (!clock_get(&current)) {
        return;
    }
    char date[sizeof last_date], text[sizeof last_time];
    clock_format(&current, date, sizeof date, text, sizeof text);
    if (strcmp(date, last_date) == 0 && strcmp(text, last_time) == 0) {
        return;
    }
    if (ui_draw_clock(screen, date, text)) {
        strcpy(last_date, date);
        strcpy(last_time, text);
    }
}

int main(void)
{
    const middleware_t hardware = middleware_init(platform_init());
    weather_init(hardware.sensor, hardware.time);
    weather_poll();
    clock_init(hardware.time);

    ui_t screen;
    const bool screen_ready = ui_init(&screen, hardware.display, "yaroslav-yarik");
    bool redraw = screen_ready;

    for (;;) {
        bool invalid_quotes = false;
        const command_t *command = stdio_text_protocol_handle_quoted(&invalid_quotes);
        if (invalid_quotes) {
            puts("ERR_ARGS");
        } else if (command != NULL) {
            api_handle(command);
        }

        if (weather_poll()) {
            redraw = screen_ready;
        }
        if (redraw && ui_draw_measurements(&screen, weather_latest())) {
            redraw = false;
        }
        if (screen_ready) {
            update_clock(&screen, hardware.time);
        }
    }
}
