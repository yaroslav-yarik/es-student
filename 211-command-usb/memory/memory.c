#include "memory.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#include "command.h"
#include "device.h"
#include "hardware/regs/addressmap.h"
#include "hardware/regs/sio.h"
#include "led.h"
#include "pico/stdlib.h"

extern char __flash_binary_start;
extern char __flash_binary_end;
extern char __boot2_start__;
extern char __boot2_end__;
extern char __etext;
extern char __data_start__;
extern char __data_end__;
extern char __bss_start__;
extern char __bss_end__;
extern char __HeapLimit;
extern char __StackBottom;
extern char __StackTop;

int main(void);
uint32_t data_variable = 100;
uint32_t bss_variable;

static void row(const char *name, uintptr_t start, uintptr_t end)
{
    printf("%-10s 0x%08" PRIxPTR " 0x%08" PRIxPTR " %8" PRIuPTR "\n",
           name, start, end, end - start);
}

void mem_info(void)
{
    const uintptr_t flash_end = XIP_BASE + PICO_FLASH_SIZE_BYTES;
    const uintptr_t boot2_size = (uintptr_t)&__boot2_end__ - (uintptr_t)&__boot2_start__;
    const uintptr_t text_size = (uintptr_t)&__etext - (uintptr_t)&__boot2_end__;
    const uintptr_t data_size = (uintptr_t)&__data_end__ - (uintptr_t)&__data_start__;
    const uintptr_t bss_size = (uintptr_t)&__bss_end__ - (uintptr_t)&__bss_start__;
    const uintptr_t heap_size = (uintptr_t)&__HeapLimit - (uintptr_t)&__bss_end__;
    const uintptr_t stack_size = (uintptr_t)&__StackTop - (uintptr_t)&__StackBottom;
    const uintptr_t image_size = (uintptr_t)&__flash_binary_end - (uintptr_t)&__flash_binary_start;

    puts("area       start      end        size");
    row("flash", XIP_BASE, flash_end);
    row("sram", SRAM_BASE, SRAM_END);
    row("rom", ROM_BASE, ROM_BASE + 16 * 1024);
    row("image", (uintptr_t)&__flash_binary_start, (uintptr_t)&__flash_binary_end);
    row("free", (uintptr_t)&__flash_binary_end, flash_end);
    row("boot2", (uintptr_t)&__boot2_start__, (uintptr_t)&__boot2_end__);
    row("text", (uintptr_t)&__boot2_end__, (uintptr_t)&__etext);
    row("data flash", (uintptr_t)&__etext, (uintptr_t)&__etext + data_size);
    row("data ram", (uintptr_t)&__data_start__, (uintptr_t)&__data_end__);
    row("bss", (uintptr_t)&__bss_start__, (uintptr_t)&__bss_end__);
    row("heap", (uintptr_t)&__bss_end__, (uintptr_t)&__HeapLimit);
    row("stack", (uintptr_t)&__StackBottom, (uintptr_t)&__StackTop);

    puts("\ntotal");
    printf("  flash image %8" PRIuPTR " = boot2 %" PRIuPTR " + text %" PRIuPTR " + data %" PRIuPTR "\n",
           image_size, boot2_size, text_size, data_size);
    printf("  flash free  %8" PRIuPTR " of %u\n",
           flash_end - (uintptr_t)&__flash_binary_end, (unsigned)PICO_FLASH_SIZE_BYTES);
    printf("  ram used    %8" PRIuPTR " = data %" PRIuPTR " + bss %" PRIuPTR "\n",
           data_size + bss_size, data_size, bss_size);
    printf("  ram free    %8" PRIuPTR " for heap and %" PRIuPTR " for stack\n",
           heap_size, stack_size);
}

static void print_object(const char *name, uintptr_t address, uint32_t value)
{
    printf("%-16s 0x%08" PRIxPTR "  %" PRIu32 "\n", name, address, value);
}

void fw_info(void)
{
    ++data_variable;
    ++bss_variable;
    uint32_t stack_variable = 1946;
    uint32_t *heap_variable = malloc(sizeof(*heap_variable));
    const uintptr_t main_address = (uintptr_t)main;
    const uintptr_t fw_info_address = (uintptr_t)fw_info;
    const uint16_t main_instruction = *(const uint16_t *)(main_address & ~1u);
    const uint16_t fw_info_instruction = *(const uint16_t *)(fw_info_address & ~1u);

    puts("object          address     value");
    printf("main             0x%08" PRIxPTR "  0x%04x\n", main_address, (unsigned)main_instruction);
    printf("fw_info          0x%08" PRIxPTR "  0x%04x\n", fw_info_address, (unsigned)fw_info_instruction);
    printf("commands         0x%08" PRIxPTR "\n", (uintptr_t)commands);
    for (uint i = 0; i < command_count; ++i) {
        printf("- %-14s 0x%08" PRIxPTR "\n", commands[i].name, (uintptr_t)commands[i].handler);
    }
    printf("DEVICE_PROJECT   0x%08" PRIxPTR "  %s\n", (uintptr_t)DEVICE_PROJECT, DEVICE_PROJECT);
    printf("DEVICE_BOARD     0x%08" PRIxPTR "  %s\n", (uintptr_t)DEVICE_BOARD, DEVICE_BOARD);
    print_object("data_variable", (uintptr_t)&data_variable, data_variable);
    print_object("bss_variable", (uintptr_t)&bss_variable, bss_variable);
    print_object("stack_variable", (uintptr_t)&stack_variable, stack_variable);
    if (heap_variable != NULL) {
        *heap_variable = 1951;
        print_object("heap_variable", (uintptr_t)heap_variable, *heap_variable);
        free(heap_variable);
    } else {
        puts("heap allocation failed");
    }
}

void boot_info(void)
{
    const uint32_t *const vectors = (const uint32_t *)0x10000100;
    const volatile uint32_t *const gpio_in =
        (const volatile uint32_t *)(SIO_BASE + SIO_GPIO_IN_OFFSET);
    const uint32_t reset_handler = vectors[1];
    const uint32_t level = (*gpio_in >> led_pin()) & 1u;

    printf("vector table   0x%08" PRIxPTR "\n", (uintptr_t)vectors);
    printf("  stack top    0x%08" PRIx32 "\n", vectors[0]);
    printf("  reset        0x%08" PRIx32 "\n", reset_handler);
    printf("  reset (even) 0x%08" PRIx32 "\n", reset_handler & ~1u);
    printf("gpio in        0x%08" PRIxPTR "\n", (uintptr_t)gpio_in);
    printf("  led bit      %" PRIu32 "\n", level);
    printf("  gpio_get     %u\n", (unsigned)gpio_get(led_pin()));
}
