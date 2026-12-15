#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const char *name;
    unsigned argc;
    const char *argv[8];
    bool truncated;
    bool quoted;
} command_t;

const command_t *stdio_text_protocol_handle(void);
const command_t *stdio_text_protocol_handle_quoted(bool *invalid_quotes);
