#include "ui/ui.h"

#include "display/display-geometry.h"
#include "display/display-text.h"

bool ui_show_splash(const display_mif_t *display)
{
    const uint16_t band = display->width / 3;
    return display_frect(display, 0, 0, band, display->height, 0xff0000) &&
           display_frect(display, band, 0, band, display->height, 0x00ff00) &&
           display_frect(display, 2 * band, 0, display->width - 2 * band, display->height, 0x0000ff) &&
           display_frect(display, 24, 110, 192, 102, 0x000000) &&
           disp_text(display, 74, 122, 0xffffff, 0x000000, "es.ant-lab.ru") &&
           disp_text(display, 46, 151, 0xffffff, 0x000000, "Встраиваемые системы:") &&
           disp_text(display, 46, 168, 0xffffff, 0x000000, "от первого знакомства") &&
           disp_text(display, 53, 185, 0xffffff, 0x000000, "до готового прибора");
}
