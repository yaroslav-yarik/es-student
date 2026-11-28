#pragma once
#include <stdbool.h>
#include <stdint.h>

uint64_t systime_us(void);
uint64_t systime_ms(void);
bool systime_period_elapsed(uint64_t *previous, uint64_t period);
