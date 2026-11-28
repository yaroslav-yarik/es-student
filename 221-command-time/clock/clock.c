#include "clock.h"

#include <inttypes.h>
#include <stdio.h>

#include "hardware/clocks.h"
#include "log.h"
#include "pico/stdlib.h"

static const uint32_t CLK_SYS_LOW_KHZ = 62500;

static void print_clock(const char *name, clock_handle_t clock, uint32_t source)
{
    const uint32_t configured_khz = clock_get_hz(clock) / 1000;
    const uint32_t measured_khz = frequency_count_khz(source);
    printf("%-8s %9" PRIu32 " %12" PRIu32 "\n",
           name, configured_khz, measured_khz);
}

void clk_info(void)
{
    puts("signal     set_khz measured_khz");
    print_clock("clk_ref", clk_ref, CLOCKS_FC0_SRC_VALUE_CLK_REF);
    print_clock("clk_sys", clk_sys, CLOCKS_FC0_SRC_VALUE_CLK_SYS);
    print_clock("clk_peri", clk_peri, CLOCKS_FC0_SRC_VALUE_CLK_PERI);
    print_clock("clk_usb", clk_usb, CLOCKS_FC0_SRC_VALUE_CLK_USB);
    print_clock("clk_adc", clk_adc, CLOCKS_FC0_SRC_VALUE_CLK_ADC);
    printf("%-8s %9s %12" PRIu32 "\n", "rosc", "-",
           frequency_count_khz(CLOCKS_FC0_SRC_VALUE_ROSC_CLKSRC));
}

void uptime(void)
{
    printf("uptime: %" PRIu64 " ms\n", time_us_64() / 1000);
}

// By default set_sys_clock_pll takes clk_peri from the USB PLL at 48 MHz.
// PICO_CLOCK_ADJUST_PERI_CLOCK_WITH_SYS_CLOCK opts into following clk_sys.
static void clk_sys_set(uint32_t khz)
{
    if (set_sys_clock_khz(khz, false)) {
        LOG_INF("clk_sys %" PRIu32 " kHz\n", khz);
    } else {
        LOG_ERR("clk_sys %" PRIu32 " kHz is not set\n", khz);
    }
}

void clk_sys_low(void)
{
    clk_sys_set(CLK_SYS_LOW_KHZ);
}

void clk_sys_default(void)
{
    clk_sys_set(SYS_CLK_KHZ);
}
