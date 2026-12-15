#include "api/api.h"
#include "api-callbacks.h"
#include "middleware/middleware.h"
#include "platform/platform.h"
#include "ui/ui.h"

#include <stdio.h>

int main(void)
{
    middleware_t *middleware = middleware_init(platform_init());
    if (middleware->ready) {
        ui_show_splash(&middleware->display);
    }
    display_api_init(middleware);

    while (true) {
        bool invalid_quotes;
        const command_t *command = stdio_text_protocol_handle_quoted(&invalid_quotes);
        if (command) {
            api_handle(command);
        } else if (invalid_quotes) {
            puts("ERR_ARGS");
        }
    }
}
