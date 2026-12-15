#pragma once

#include "api/api.h"

#include <stdint.h>

typedef struct {
    const char *name;
    const char *description;
    void (*callback)(const command_t *command);
} api_command_t;

extern const api_command_t api_commands[];
extern const uint32_t api_command_count;
