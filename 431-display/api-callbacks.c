#include "api-callbacks.h"

#include "api/api-commands.h"
#include "api-parser/api-parser.h"
#include "display/display-geometry.h"
#include "display/display-text.h"
#include "display/display.h"

#include <stdio.h>

static const middleware_t *device;

void display_api_init(const middleware_t *middleware)
{
    device = middleware;
}

static void display_result(bool ok)
{
    puts(ok ? "OK" : "ERR_DISPLAY");
}

static void version_command(const command_t *command)
{
    puts(command->argc == 0 ? "OK 431-display" : "ERR_ARGS");
}

static void test_bus_command(const command_t *command)
{
    if (command->argc != 0) {
        puts("ERR_ARGS");
        return;
    }
    puts(ili9341_bus_test(&device->ili9341) ? "OK MADCTL 0x48 0xA8 RESTORED" : "ERR_DISPLAY");
}

static void read_id_command(const command_t *command)
{
    if (command->argc != 0) {
        puts("ERR_ARGS");
        return;
    }
    uint16_t id;
    if (!ili9341_read_id(&device->ili9341, &id) || id == 0 || id == UINT16_MAX) {
        puts("ERR_DISPLAY");
        return;
    }
    printf("OK ID 0x%04X\n", (unsigned)id);
}

static void backlight_command(const command_t *command)
{
    bool enabled;
    if (!api_parse_backlight(command, &enabled)) {
        puts("ERR_ARGS");
        return;
    }
    ili9341_set_backlight(&device->ili9341, enabled);
    puts("OK");
}

static void size_command(const command_t *command)
{
    if (command->argc != 0) {
        puts("ERR_ARGS");
        return;
    }
    if (!device->ready) {
        puts("ERR_DISPLAY");
        return;
    }
    printf("OK %u %u\n", (unsigned)device->display.width, (unsigned)device->display.height);
}

static void screen_command(const command_t *command)
{
    display_mif_color_t rgb;
    if (!api_parse_screen(command, &rgb)) {
        puts("ERR_ARGS");
        return;
    }
    display_result(device->ready && display_screen(&device->display, rgb));
}

static void pixel_command(const command_t *command)
{
    uint16_t x, y;
    display_mif_color_t rgb;
    if (!api_parse_pixel(command, &x, &y, &rgb)) {
        puts("ERR_ARGS");
        return;
    }
    display_result(device->ready && display_pixel(&device->display, x, y, rgb));
}

typedef bool (*draw_shape_t)(const display_mif_t *, uint16_t, uint16_t, uint16_t,
                             uint16_t, display_mif_color_t);

static void draw_shape(const command_t *command, draw_shape_t draw)
{
    uint16_t x, y, a, b;
    display_mif_color_t rgb;
    if (!api_parse_shape(command, &x, &y, &a, &b, &rgb)) {
        puts("ERR_ARGS");
        return;
    }
    display_result(device->ready && draw(&device->display, x, y, a, b, rgb));
}

static void line_command(const command_t *command)
{
    draw_shape(command, display_line);
}

static void rect_command(const command_t *command)
{
    draw_shape(command, display_rect);
}

static void filled_rect_command(const command_t *command)
{
    draw_shape(command, display_frect);
}

static void text_command(const command_t *command)
{
    uint16_t x, y;
    display_mif_color_t fg, bg;
    const char *text;
    if (!api_parse_text(command, &x, &y, &fg, &bg, &text)) {
        puts("ERR_ARGS");
        return;
    }
    display_result(device->ready && disp_text(&device->display, x, y, fg, bg, text));
}

const api_command_t api_commands[] = {
    {"version", "show firmware name", version_command},
    {"disp_test_bus", "check SPI connection", test_bus_command},
    {"disp_id", "read controller ID", read_id_command},
    {"disp_backlight", "<0|1>", backlight_command},
    {"disp_size", "show display dimensions", size_command},
    {"disp_screen", "<0xRRGGBB>", screen_command},
    {"disp_px", "<x> <y> <0xRRGGBB>", pixel_command},
    {"disp_line", "<x0> <y0> <x1> <y1> <0xRRGGBB>", line_command},
    {"disp_rect", "<x> <y> <w> <h> <0xRRGGBB>", rect_command},
    {"disp_frect", "<x> <y> <w> <h> <0xRRGGBB>", filled_rect_command},
    {"disp_text", "<x> <y> <fg> <bg> \"<text>\"", text_command},
};

const uint32_t api_command_count = sizeof api_commands / sizeof api_commands[0];
