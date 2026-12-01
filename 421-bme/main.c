#include "api/api.h"
#include "platform/platform.h"
#include "stdio-text-protocol/stdio-text-protocol.h"

int main(void)
{
    platform_init();
    for (;;) {
        const command_t *command = stdio_text_protocol_handle();
        if (command) {
            api_handle(command);
        }
        logic_handle();
    }
}
