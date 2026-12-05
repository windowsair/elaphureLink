#pragma once
#ifndef EL_COMMAND_H
#define EL_COMMAND_H

#include <stddef.h>
#include <stdint.h>

#define EL_VENDOR_COMMAND_PREFIX      0x88U
#define EL_VENDOR_COMMAND_HEADER_SIZE 4U

/* Command types */
#define EL_VENDOR_CMD_CAPABILITY             0x00U
#define EL_VENDOR_CMD_NATIVE_PASSTHROUGH     0x01U
#define EL_VENDOR_CMD_VENDOR_SCOPE_ENTER     0x02U
#define EL_VENDOR_CMD_VENDOR_SCOPE_EXIT      0x03U
#define EL_VENDOR_CMD_FLASHOS_LOAD_ALGORITHM 0x04U
#define EL_VENDOR_CMD_FLASHOS_EXECUTE        0x05U
#define EL_VENDOR_CMD_FLASHOS_ERASE_SECTOR   0x06U
#define EL_VENDOR_CMD_FLASHOS_PROGRAM_PAGE   0x07U
#define EL_VENDOR_CMD_OUTSTANDING_CONFIGURE  0x08U

/* Response status */
#define EL_VENDOR_STATUS_OK      0x00U
#define EL_VENDOR_STATUS_FAILED  0x01U
#define EL_VENDOR_STATUS_PENDING 0x02U

/* Capability bitmap helpers */
#define EL_VENDOR_CAPABILITY_BYTE_INDEX(command_type) ((command_type) >> 3)
#define EL_VENDOR_CAPABILITY_BIT_MASK(command_type)   (0x80U >> ((command_type) & 0x07U))

/* Vendor scope / outstanding window */
#define EL_VENDOR_OUTSTANDING_QUERY_WINDOW   0x0000U
#define EL_VENDOR_OUTSTANDING_DEFAULT_WINDOW 0x0001U
#define EL_VENDOR_HOST_MAX_OUTSTANDING       4U /* host config */

/* FlashOS load algorithm flags */
#define EL_VENDOR_LOAD_ALGORITHM_DESCRIPTION_PRESENT (1U << 7)
#define EL_VENDOR_LOAD_ALGORITHM_LAST_DATA          (1U << 6)
#define EL_VENDOR_LOAD_ALGORITHM_FLAGS_RESERVED     (0xFFFFFF3FU)

/* FlashOS program page flag */
#define EL_VENDOR_PROGRAM_PAGE_LAST_DATA 0x80U

#define EL_PAGE_FLASH_CHUNK_SIZE 1024

#pragma pack(push, 1)

/**
 * FlashOS description field.
 *
 * This structure is only present when
 * EL_VENDOR_LOAD_ALGORITHM_DESCRIPTION_PRESENT is set.
 */
typedef struct el_vendor_flashos_description {
    uint32_t break_pointer_address;
    uint32_t stack_pointer_value;
    uint32_t static_base_value;
    uint32_t program_page_address;
    uint32_t blank_check_address;
    uint32_t erase_sector_address;
    uint32_t ram_buffer_save_address;
    uint8_t  value_empty;
    uint8_t  reserved[3];
} el_vendor_flashos_description_t;

typedef struct el_vendor_flashos_execute_request {
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t pc;
    uint32_t sb;
    uint32_t sp;
    uint32_t lr;
} el_vendor_flashos_execute_request_t;

typedef struct el_vendor_flashos_erase_sector_request {
    uint32_t start_address;
    uint32_t size;
} el_vendor_flashos_erase_sector_request_t;

typedef struct el_vendor_outstanding_configure_request {
    uint16_t requested_window;
} el_vendor_outstanding_configure_request_t;

typedef struct el_vendor_outstanding_configure_response {
    uint16_t current_window;
    uint16_t max_window;
} el_vendor_outstanding_configure_response_t;

#pragma pack(pop)

#ifdef __cplusplus
static_assert(sizeof(el_vendor_flashos_description_t) == 32, "Unexpected FlashOS description size");
static_assert(sizeof(el_vendor_flashos_execute_request_t) == 32, "Unexpected execute request size");
static_assert(sizeof(el_vendor_flashos_erase_sector_request_t) == 8, "Unexpected erase request size");
static_assert(sizeof(el_vendor_outstanding_configure_request_t) == 2, "Unexpected outstanding request size");
static_assert(sizeof(el_vendor_outstanding_configure_response_t) == 4, "Unexpected outstanding response size");
#endif

#endif
