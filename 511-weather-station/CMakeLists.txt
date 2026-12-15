cmake_minimum_required(VERSION 3.15)

set(PICO_BOARD pico)
include(pico_sdk_import.cmake)
project(511_weather_station C CXX ASM)
pico_sdk_init()

add_compile_options(-Wall -Wextra)
add_compile_definitions(PICO_STDIO_USB_STDOUT_TIMEOUT_US=10000)

add_subdirectory(../libs/interfaces interfaces)
add_subdirectory(../libs/stdio-text-protocol stdio-text-protocol)
add_subdirectory(../libs/api api)
add_subdirectory(../libs/bme280-driver bme280-driver)
add_subdirectory(../libs/ili9341 ili9341)
add_subdirectory(../libs/display display)

add_executable(${PROJECT_NAME}
    main.c
    api-callbacks.c
    api-parser/api-parser.c
    platform/platform.c
    middleware/middleware.c
    weather/weather.c
    ui/ui.c
    clock/clock.c
)
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(${PROJECT_NAME} PRIVATE
    api bme280_driver display hardware_i2c hardware_spi ili9341 pif pico_stdlib
)
pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)
pico_add_extra_outputs(${PROJECT_NAME})
