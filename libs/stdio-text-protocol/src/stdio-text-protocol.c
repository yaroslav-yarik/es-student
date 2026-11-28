#include "stdio-text-protocol/stdio-text-protocol.h"

#include <stdio.h>

#include "pico/stdlib.h"

static char line[64];
static unsigned length;
static bool overflow;

static const command_t *finish_line(void)
{
    static command_t command;
    command = (command_t){0};
    command.truncated = overflow;
    line[length] = '\0';

    char *next = line;
    while (*next != '\0') {
        if (*next == ' ') {
            ++next;
            continue;
        }
        const char *word = next;
        while (*next != '\0' && *next != ' ') {
            ++next;
        }
        if (*next == ' ') {
            *next++ = '\0';
        }
        if (!command.name) {
            command.name = word;
        } else if (command.argc < 4) {
            command.argv[command.argc++] = word;
        } else {
            command.truncated = true;
        }
    }
    length = 0;
    overflow = false;
    return (command.name || command.truncated) ? &command : NULL;
}

const command_t *stdio_text_protocol_handle(void)
{
    const int c = getchar_timeout_us(0);
    if (c == '\r' || c == '\n') {
        if (length == 0) {
            return NULL;
        }
        const command_t *command = finish_line();
        putchar('\n');
        return command;
    }
    if (c == 0x08 || c == 0x7f) {
        if (length > 0) {
            --length;
            overflow = false;
            putchar('\b');
            putchar(' ');
            putchar('\b');
        }
    } else if (c >= 0x20 && c <= 0x7e) {
        if (length < sizeof line - 1) {
            line[length++] = (char)c;
            putchar(c);
        } else {
            overflow = true;
        }
    }
    return NULL;
}
