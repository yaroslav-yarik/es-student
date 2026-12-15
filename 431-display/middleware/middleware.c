#include "middleware/middleware.h"

middleware_t *middleware_init(pif_t *pif)
{
    static middleware_t middleware;
    ili9341_init(&middleware.ili9341, &middleware.display, &pif->spi, &pif->cs, &pif->dc,
                 &pif->reset, &pif->backlight, &pif->time);
    middleware.ready = ili9341_start(&middleware.ili9341) &&
                       ili9341_bus_test(&middleware.ili9341);
    return &middleware;
}
