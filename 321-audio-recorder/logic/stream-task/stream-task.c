#include "stream-task.h"

#include "platform/platform.h"

_Static_assert(sizeof(stream_header_t) == 6, "Unexpected stream header size");

static stream_task_callback_t callback;
static stream_state_t state;
static uint8_t bits;
static uint32_t frames;
static uint32_t samples;

void stream_task_init(stream_task_callback_t on_frame)
{
    callback = on_frame;
    state = STREAM_STATE_IDLE;
}

bool stream_task_start(uint8_t requested_bits)
{
    if (!callback || state == STREAM_STATE_RUN || !platform_stream_start(requested_bits)) {
        return false;
    }
    bits = requested_bits;
    frames = 0;
    samples = 0;
    state = STREAM_STATE_RUN;
    return true;
}

void stream_task_stop(void)
{
    if (state == STREAM_STATE_RUN) {
        platform_stream_stop();
        state = STREAM_STATE_IDLE;
    }
}

void stream_task_handle(void)
{
    if (state != STREAM_STATE_RUN) {
        return;
    }
    uint32_t count;
    const uint8_t *data = platform_stream_next(&count);
    if (!data) {
        return;
    }
    const stream_header_t header = {
        .sync_word = STREAM_SYNC_WORD,
        .number = (uint16_t)frames,
        .count = (uint16_t)count,
    };
    callback(&header, data, count * (bits / 8));
    platform_stream_release();
    ++frames;
    samples += count;
}

stream_state_t stream_task_get_state(void)
{
    return state;
}

uint8_t stream_task_get_bits(void)
{
    return bits;
}

uint32_t stream_task_get_frames(void)
{
    return frames;
}

uint32_t stream_task_get_samples(void)
{
    return samples;
}

uint32_t stream_task_get_overruns(void)
{
    return platform_stream_overruns();
}
