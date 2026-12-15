#include "api-parser/api-parser.h"

#include <string.h>

static bool parse_coordinate(const char *text, uint16_t *result)
{
    if (*text == '\0') {
        return false;
    }

    uint32_t value = 0;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9') {
            return false;
        }
        value = value * 10u + (uint32_t)(*text - '0');
        if (value > UINT16_MAX) {
            return false;
        }
    }
    *result = (uint16_t)value;
    return true;
}

static bool parse_color(const char *text, display_mif_color_t *result)
{
    if (strlen(text) != 8 || text[0] != '0' || text[1] != 'x') {
        return false;
    }

    display_mif_color_t rgb = 0;
    for (size_t i = 2; i < 8; ++i) {
        const char digit = text[i];
        unsigned value;
        if (digit >= '0' && digit <= '9') {
            value = (unsigned)(digit - '0');
        } else if (digit >= 'A' && digit <= 'F') {
            value = (unsigned)(digit - 'A') + 10u;
        } else if (digit >= 'a' && digit <= 'f') {
            value = (unsigned)(digit - 'a') + 10u;
        } else {
            return false;
        }
        rgb = (rgb << 4u) | value;
    }
    *result = rgb;
    return true;
}

bool api_parse_backlight(const command_t *command, bool *enabled)
{
    if (command->argc != 1) {
        return false;
    }
    const char *argument = command->argv[0];
    if (strcmp(argument, "0") != 0 && strcmp(argument, "1") != 0) {
        return false;
    }
    *enabled = argument[0] == '1';
    return true;
}

bool api_parse_screen(const command_t *command, display_mif_color_t *rgb)
{
    return command->argc == 1 && parse_color(command->argv[0], rgb);
}

bool api_parse_pixel(const command_t *command, uint16_t *x, uint16_t *y,
                     display_mif_color_t *rgb)
{
    return command->argc == 3 && parse_coordinate(command->argv[0], x) &&
           parse_coordinate(command->argv[1], y) && parse_color(command->argv[2], rgb);
}

bool api_parse_shape(const command_t *command, uint16_t *x, uint16_t *y,
                     uint16_t *a, uint16_t *b, display_mif_color_t *rgb)
{
    return command->argc == 5 && parse_coordinate(command->argv[0], x) &&
           parse_coordinate(command->argv[1], y) && parse_coordinate(command->argv[2], a) &&
           parse_coordinate(command->argv[3], b) && parse_color(command->argv[4], rgb);
}

bool api_parse_text(const command_t *command, uint16_t *x, uint16_t *y,
                    display_mif_color_t *fg, display_mif_color_t *bg, const char **text)
{
    if (command->argc != 5 || command->argv[4][0] == '\0' ||
        !parse_coordinate(command->argv[0], x) || !parse_coordinate(command->argv[1], y) ||
        !parse_color(command->argv[2], fg) || !parse_color(command->argv[3], bg)) {
        return false;
    }
    *text = command->argv[4];
    return true;
}
