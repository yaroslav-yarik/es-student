#include "stdio-text-protocol/stdio-text-protocol.h"

#include "pico/stdlib.h"

#include <stdio.h>

static char line[128];
static size_t length;
static bool overflow;

static bool read_quoted_word(char **read, char **write)
{
    ++*read;
    while (**read != '"' && **read != '\0') {
        if (**read == '\\') {
            ++*read;
            if (**read != '\\' && **read != '"') {
                return false;
            }
        }
        *(*write)++ = *(*read)++;
    }

    if (**read != '"') {
        return false;
    }
    ++*read;
    return **read == ' ' || **read == '\0';
}

static const command_t *finish_line(bool *invalid_quotes)
{
    static command_t command;
    command = (command_t){.truncated = overflow, .quoted = true};
    line[length] = '\0';
    length = 0;
    overflow = false;
    if (command.truncated) {
        return &command;
    }

    char *read = line;
    char *write = line;
    for (;;) {
        while (*read == ' ') {
            ++read;
        }
        if (*read == '\0') {
            return command.name ? &command : NULL;
        }
        if (command.argc == sizeof command.argv / sizeof command.argv[0]) {
            command.truncated = true;
            return &command;
        }

        const char *word = write;
        if (*read == '"') {
            if (!read_quoted_word(&read, &write)) {
                *invalid_quotes = true;
                return NULL;
            }
        } else {
            while (*read != ' ' && *read != '\0') {
                *write++ = *read++;
            }
        }
        if (*read == ' ') {
            ++read;
        }
        *write++ = '\0';

        if (command.name) {
            command.argv[command.argc++] = word;
        } else {
            command.name = word;
        }
    }
}

const command_t *stdio_text_protocol_handle_quoted(bool *invalid_quotes)
{
    *invalid_quotes = false;
    const int c = getchar_timeout_us(0);
    if (c == '\r' || c == '\n') {
        if (length == 0) {
            return NULL;
        }
        putchar('\n');
        return finish_line(invalid_quotes);
    }
    if (c == 0x08 || c == 0x7f) {
        if (length > 0 && !overflow) {
            --length;
            fputs("\b \b", stdout);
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
