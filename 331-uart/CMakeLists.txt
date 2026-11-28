cmake_minimum_required(VERSION 3.15)

set(PICO_BOARD pico)
set(PICO_PLATFORM rp2040)
include(pico_sdk_import.cmake)
project(331_uart)
pico_sdk_init()

add_subdirectory(../libs ${CMAKE_BINARY_DIR}/libs)
target_compile_definitions(profiling PUBLIC PROFILING_ENABLED=1)

add_library(platform STATIC platform/platform.c)
target_include_directories(platform PUBLIC .)
target_link_libraries(platform PRIVATE pico_stdlib hardware_adc hardware_uart hardware_irq hardware_dma)

add_library(logic STATIC logic/api/api.c logic/api/api-callbacks.c
    logic/led-task/led-task.c logic/button-task/button-task.c logic/pi-task/pi-task.c
    logic/edge-task/edge-task.c logic/uart-task/uart-task.c logic/block-task/block-task.c)
target_include_directories(logic PUBLIC logic PRIVATE .)
target_link_libraries(logic PUBLIC stdio_text_protocol PRIVATE platform systime profiling device)

add_executable(${PROJECT_NAME} main.c)
target_link_libraries(${PROJECT_NAME} PRIVATE logic platform profiling logging pico_stdlib)
target_compile_options(${PROJECT_NAME} PRIVATE -Wall)
target_compile_options(logic PRIVATE -Wall)
target_compile_definitions(logic PRIVATE FIRMWARE_BOARD="${PICO_BOARD}")
target_compile_options(platform PRIVATE -Wall)
pico_set_linker_script(${PROJECT_NAME} "${CMAKE_CURRENT_SOURCE_DIR}/memmap_rp2040.ld")
pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)
pico_add_extra_outputs(${PROJECT_NAME})
