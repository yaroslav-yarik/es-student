#include "device.h"

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>

#include "hardware/regs/addressmap.h"
#include "hardware/regs/sysinfo.h"
#include "pico/unique_id.h"
#include "pico/version.h"

struct info_t device_card = {
    .version = 0x00010000,
    .name = DEVICE_NAME,
    .revision = 2,
};

void device_info(void)
{
    char board_id[PICO_UNIQUE_BOARD_ID_SIZE_BYTES * 2 + 1];
    pico_get_unique_board_id_string(board_id, sizeof board_id);

    const volatile uint32_t *chip_id = (const volatile uint32_t *)(SYSINFO_BASE + SYSINFO_CHIP_ID_OFFSET);
    const uint32_t id = *chip_id;
    const uint32_t manufacturer = (id & SYSINFO_CHIP_ID_MANUFACTURER_BITS) >> SYSINFO_CHIP_ID_MANUFACTURER_LSB;
    const uint32_t part = (id & SYSINFO_CHIP_ID_PART_BITS) >> SYSINFO_CHIP_ID_PART_LSB;
    const uint32_t revision = (id & SYSINFO_CHIP_ID_REVISION_BITS) >> SYSINFO_CHIP_ID_REVISION_LSB;

    printf("project: %s\n", DEVICE_PROJECT);
    printf("repo: %s\n", DEVICE_REPO);
    printf("board: %s\n", DEVICE_BOARD);
    printf("serial: %s\n", board_id);
    printf("chip: manufacturer 0x%03" PRIx32 ", part 0x%04" PRIx32 ", revision %" PRIu32 "\n",
           manufacturer, part, revision);
    printf("pico-sdk: %s\n", PICO_SDK_VERSION_STRING);
}

void dev_info(void)
{
    printf("struct          address     size offset value\n");
    printf("device_card     0x%08" PRIxPTR " %5zu\n",
           (uintptr_t)&device_card, sizeof(device_card));
    printf("- version       0x%08" PRIxPTR " %5zu %6zu 0x%08" PRIx32 "\n",
           (uintptr_t)&device_card.version, sizeof(device_card.version),
           offsetof(struct info_t, version), device_card.version);
    printf("- name          0x%08" PRIxPTR " %5zu %6zu %s\n",
           (uintptr_t)device_card.name, sizeof(device_card.name),
           offsetof(struct info_t, name), device_card.name);
    printf("- revision      0x%08" PRIxPTR " %5zu %6zu %u\n",
           (uintptr_t)&device_card.revision, sizeof(device_card.revision),
           offsetof(struct info_t, revision), (unsigned)device_card.revision);

    const size_t fields = sizeof(device_card.version) + sizeof(device_card.name)
        + sizeof(device_card.revision);
    printf("fields %zu, sizeof %zu, padding %zu\n",
           fields, sizeof(device_card), sizeof(device_card) - fields);
}
