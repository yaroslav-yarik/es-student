#include "platform.h"

#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

#define VOLTAGE_PIN 26
#define VOLTAGE_ADC_CHANNEL 0
#define TEMP_ADC_CHANNEL 4

static const unsigned led_pin = 25;
static const unsigned button_pin = 15;
static const unsigned charge_pin = 22;
static const float volts_per_count = 3.3f / 4096.0f;

void platform_init(void)
{
    stdio_init_all();
    gpio_init(led_pin);
    gpio_set_dir(led_pin, GPIO_OUT);
    gpio_init(button_pin);
    gpio_set_dir(button_pin, GPIO_IN);
    gpio_pull_up(button_pin);

    gpio_init(charge_pin);
    gpio_put(charge_pin, false);
    gpio_set_dir(charge_pin, GPIO_OUT);

    adc_init();
    adc_gpio_init(VOLTAGE_PIN);
    adc_set_temp_sensor_enabled(true);
}

void platform_led_set(bool on)
{
    gpio_put(led_pin, on);
}

bool platform_button_read(void)
{
    return !gpio_get(button_pin);
}

float platform_voltage_read(void)
{
    adc_select_input(VOLTAGE_ADC_CHANNEL);
    return adc_read() * volts_per_count;
}

float platform_temp_read(void)
{
    adc_select_input(TEMP_ADC_CHANNEL);
    const float voltage = adc_read() * volts_per_count;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}

void platform_charge_set(bool on)
{
    gpio_put(charge_pin, on);
}
