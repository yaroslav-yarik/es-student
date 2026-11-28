#include "api-commands.h"

#include <stdio.h>
#include <string.h>

#include "platform/platform.h"

static int hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    return c >= 'A' && c <= 'F' ? 10 + c - 'A' : -1;
}

static bool read_byte(const char *text, uint8_t *byte)
{
    if (strlen(text) != 4 || text[0] != '0' || text[1] != 'x') {
        return false;
    }
    const int hi = hex_digit(text[2]);
    const int lo = hex_digit(text[3]);
    if (hi < 0 || lo < 0) {
        return false;
    }
    *byte = (uint8_t)(hi * 16 + lo);
    return true;
}

static bool read_address(const char *text, uint8_t *address)
{
    return read_byte(text, address) && *address >= 0x08 && *address <= 0x77;
}

static bool read_cs(const char *text, uint8_t *cs)
{
    return read_byte(text, cs) && *cs < PLATFORM_SPI_CS_COUNT;
}

static void cmd_i2c_read_reg(const command_t *command)
{
    uint8_t address, reg, value;
    if (command->argc != 2 || !read_address(command->argv[0], &address) ||
        !read_byte(command->argv[1], &reg)) {
        puts("error: usage i2c_read_reg <address> <register>");
        return;
    }
    if (!platform_i2c_read(address, reg, &value)) {
        puts("error: i2c transfer");
        return;
    }
    printf("i2c: addr 0x%02X reg 0x%02X value 0x%02X\n", address, reg, value);
}

static void cmd_i2c_write_reg(const command_t *command)
{
    uint8_t address, reg, value;
    if (command->argc != 3 || !read_address(command->argv[0], &address) ||
        !read_byte(command->argv[1], &reg) || !read_byte(command->argv[2], &value)) {
        puts("error: usage i2c_write_reg <address> <register> <value>");
        return;
    }
    if (!platform_i2c_write(address, reg, value)) {
        puts("error: i2c transfer");
        return;
    }
    printf("i2c: addr 0x%02X reg 0x%02X sent 0x%02X\n", address, reg, value);
}

static void cmd_spi_write(const command_t *command)
{
    uint8_t cs, control, value;
    if (command->argc != 3 || !read_cs(command->argv[0], &cs) ||
        !read_byte(command->argv[1], &control) || !read_byte(command->argv[2], &value)) {
        puts("error: usage spi_write <cs> <command> <value>");
        return;
    }
    platform_spi_write(cs, control, value);
    printf("spi: cs 0x%02X command 0x%02X sent 0x%02X\n", cs, control, value);
}

static void cmd_spi_read(const command_t *command)
{
    uint8_t cs, control, pause_us = 0;
    if ((command->argc != 2 && command->argc != 3) ||
        !read_cs(command->argv[0], &cs) || !read_byte(command->argv[1], &control) ||
        (command->argc == 3 && !read_byte(command->argv[2], &pause_us))) {
        puts("error: usage spi_read <cs> <command> [pause_us]");
        return;
    }
    const uint8_t value = platform_spi_read(cs, control, pause_us);
    printf("spi: cs 0x%02X command 0x%02X value 0x%02X\n", cs, control, value);
}

const api_command_t api_commands[] = {
    {"i2c_write_reg", "<address> <register> <value>", cmd_i2c_write_reg},
    {"i2c_read_reg", "<address> <register>", cmd_i2c_read_reg},
    {"spi_write", "<cs> <command> <value>", cmd_spi_write},
    {"spi_read", "<cs> <command> [pause_us]", cmd_spi_read},
    {0},
};
