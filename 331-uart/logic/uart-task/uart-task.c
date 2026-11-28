#include "uart-task.h"

#include <string.h>

#include "systime/systime.h"

typedef enum { UART_STATE_IDLE, UART_STATE_SEND, UART_STATE_QUIET } uart_state_t;
static uart_state_t state;
static platform_uart_t transmitter;
static platform_uart_t receiver;
static uint8_t outgoing[UART_TASK_MAX];
static size_t size;
static size_t sent;
static uint64_t quiet_since;
static uart_task_callback_t callback;

bool uart_task_start(platform_uart_t tx, platform_uart_t rx, const uint8_t *data, size_t length,
                     uart_task_callback_t on_done)
{
    if (uart_task_busy() || length > UART_TASK_MAX || !data || !on_done) {
        return false;
    }
    platform_uart_clear(rx);
    transmitter = tx;
    receiver = rx;
    memcpy(outgoing, data, length);
    size = length;
    sent = 0;
    callback = on_done;
    state = UART_STATE_SEND;
    return true;
}

bool uart_task_busy(void)
{
    return state != UART_STATE_IDLE;
}

void uart_task_handle(void)
{
    switch (state) {
    case UART_STATE_IDLE:
        break;
    case UART_STATE_SEND:
        while (sent < size && platform_uart_put(transmitter, outgoing[sent])) {
            ++sent;
        }
        if (sent == size && !platform_uart_busy(transmitter)) {
            quiet_since = systime_us();
            state = UART_STATE_QUIET;
        }
        break;
    case UART_STATE_QUIET:
        if (systime_us() - quiet_since >= 1000) {
            uint8_t incoming[UART_TASK_MAX];
            const size_t received = platform_uart_read(receiver, incoming, sizeof(incoming));
            const uint32_t errors = platform_uart_errors(receiver);
            state = UART_STATE_IDLE;
            callback(incoming, received, errors);
        }
        break;
    }
}
