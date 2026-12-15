#pragma once

#include "bme280-driver.h"
#include "interfaces/pif.h"
#include "mif/display-mif.h"

typedef struct {
    bme280_t *sensor;
    const display_mif_t *display;
    const time_pif_t *time;
} middleware_t;

middleware_t middleware_init(pif_t *platform);
