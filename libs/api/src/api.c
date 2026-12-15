#include "api/api-commands.h"

#include <stdio.h>
#include <string.h>

void api_handle(const command_t *command)
{
    if (command->truncated) {
        if (command->quoted) {
            puts("error: command longer than 127 characters or 8 arguments");
        } else {
            puts("error: command longer than 63 characters or 4 arguments");
        }
        return;
    }
    if (strcmp(command->name, "help") == 0) {
        if (command->argc != 0) {
            puts("ERR_ARGS");
            return;
        }
        puts("help             list of commands");
        for (uint32_t i = 0; i < api_command_count; ++i) {
            printf("%-16s %s\n", api_commands[i].name, api_commands[i].description);
        }
        return;
    }
    for (uint32_t i = 0; i < api_command_count; ++i) {
        if (strcmp(command->name, api_commands[i].name) == 0) {
            api_commands[i].callback(command);
            return;
        }
    }
    printf("error: unknown command '%s', try help\n", command->name);
}
