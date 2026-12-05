#pragma once
#ifndef IPC_COMMON_HPP
#define IPC_COMMON_HPP
#include <cstddef>
#include <stdint.h>
#include "windows.h"

/**
 * DOC: Async Operation
 *
 * Async mode provides a high throughput channel for elaphureLink vendor
 * commands. It uses two lock-free ring buffers in the shared memory, one per
 * direction. Each ring is SPSC (single producer, single consumer):
 *
 *   - Command ring  (producer_page): producer is RDDI side, consumer is PROXY side
 *   - Response ring (consumer_page): producer is PROXY side, consumer is RDDI side
 *
 * ------------------------
 *
 * 1.a Async session for PROXY (server side):
 *
 *    while (is_running) {
 *        handle_enter_control_transaction();
 *        if (is_in_vendor_scope(ctx)) {
 *            recv_command();   // get_next_async_buffer(ctx, COMMAND_CONSUMER, ...)
 *            send_response();  // get_next_async_buffer(ctx, RESPONSE_PRODUCER, ...)
 *        }
 *    }
 *
 * ------------------------
 *
 * 1.b Async session for RDDI (client side):
 *
 *    async_buffer_init(ctx);
 *    set_vendor_scope_status(ctx, true);
 *    async_client_connect(ctx);
 *
 *    // Now the async session is established.
 *    while (session_active) {
 *        send_command();   // get_next_async_buffer(ctx, COMMAND_PRODUCER, ...)
 *        recv_response();  // get_next_async_buffer(ctx, RESPONSE_CONSUMER, ...)
 *    }
 *
 * ------------------------
 *
 * 2. Force close (proxy side, e.g. socket error or user abort):
 *
 *    async_close_notify(ctx);
 *
 * ------------------------
 *
 * 3. Normal close (initiated by the RDDI side):
 *
 *    // Drain outstanding responses, then send el_vendor_scope_exit
 *    // and wait for the final response.
 *    el_vendor_scope_exit(handle);
 *
 */

// TODO: private kernel object namespace
#define EL_SHARED_MEMORY_NAME  "elaphure.Memory"
#define EL_SHARED_MEMORY_SIZE  4096 * 1001

#define EL_EVENT_PRODUCER_NAME "elaphure.Event.Producer"
#define EL_EVENT_CONSUMER_NAME "elaphure.Event.Consumer"

#define EL_EVENT_ASYNC_COMMAND_PRODUCER_NAME  "elaphure.async.command.producer"
#define EL_EVENT_ASYNC_COMMAND_CONSUMER_NAME  "elaphure.async.command.consumer"
#define EL_EVENT_ASYNC_RESPONSE_PRODUCER_NAME "elaphure.async.response.producer"
#define EL_EVENT_ASYNC_RESPONSE_CONSUMER_NAME "elaphure.async.response.consumer"
#define EL_EVENT_ASYNC_CONNECT_CLOSED_NAME    "elaphure.async.response.connect.close"

struct async_event_context {
    HANDLE command_producer_event;
    HANDLE command_consumer_event;

    HANDLE response_producer_event;
    HANDLE response_consumer_event;

    HANDLE connect_closed_event;
};

enum async_buffer_status {
    BUFFER_IDLE   = 0,
    BUFFER_IN_USE = 1,
};

enum async_buffer_direction {
    COMMAND_PRODUCER  = 0, // rddi
    COMMAND_CONSUMER  = 1, // proxy
    RESPONSE_PRODUCER = 2, // proxy
    RESPONSE_CONSUMER = 3, // rddi
};

enum async_buffer_result {
    ASYNC_BUFFER_OK = 0,
    ASYNC_BUFFER_TIMEOUT,
    ASYNC_BUFFER_CLOSED,
};

struct async_memory_context {
    uint32_t buffer_status;
    int32_t  length;
    uint8_t  data[1500];
    int32_t  reserved1;
};

#define EL_MAX_ASYNC_BUFFER_SIZE 1024
#define EL_ASYNC_BUFFER_DATA_SIZE (sizeof(((struct async_memory_context *)0)->data))

typedef struct el_memory_ {
    // for RDDI
    union {
        struct
        {
            uint32_t command_count;
            uint32_t data_len;
            uint8_t  data[4096 * 500 - 4 * 2];
        };
        struct {
            uint32_t                    producer_idx; // rddi
            uint32_t                    consumer_idx; // proxy
            struct async_memory_context async_ctx[EL_MAX_ASYNC_BUFFER_SIZE];
        };
        uint8_t base[4096 * 500];
    } producer_page;

    // for proxy
    union {
        struct {
            uint32_t command_response;
            uint32_t data_len;
            uint8_t  data[4096 * 500 - 4 * 2];
        };
        struct {
            uint32_t                    producer_idx; // proxy
            uint32_t                    consumer_idx; // rddi
            struct async_memory_context async_ctx[EL_MAX_ASYNC_BUFFER_SIZE];
        };
        uint8_t base[4096 * 500];
    } consumer_page;

    union {
        struct
        {
            // elaphureLink.Proxy version info
            uint32_t major_version;
            uint32_t minor_version;
            uint32_t revision;
            char     version_string[240];

            // elaphureLink.Proxy status
            uint32_t is_proxy_ready; // 1: ready, 0: not ready. The proxy will pre-read the base information, and change this filed to the ready state.
            /**
             * @brief is_vendor_scope
             * - 1: vendor scope is active.
             *
             * Set by the RDDI side only (except for force close).
             */
            uint32_t is_vendor_scope;

            // DAP info
            uint32_t capabilities;
            char     product_name[160];
            char     serial_number[160];
            char     firmware_version[20];
            uint32_t device_dap_buffer_size;
            char     enable_vendor_command;

            uint32_t vendor_outstanding_window; // current outstanding window, default 1
            uint32_t vendor_control_request;    // 0: none, otherwise an elaphureLink command type
        };
        uint8_t base[4096];
    } info_page;

} el_memory_t;

#define CHECK_EL_MEMORY_ALIGN(member, offset_index) \
    static_assert(offsetof(el_memory_t, member) == offset_index, "Unpredictable alignment behavior")
#define CHECK_EL_MEMORY_RELATIVE_OFFSET(previous_member, member2, expected_offset)                            \
    static_assert(offsetof(el_memory_t, member2) == offsetof(el_memory_t, previous_member) + expected_offset, \
                  "Relative member offset check failed for " #member2 ": expected offset " #expected_offset)

CHECK_EL_MEMORY_ALIGN(producer_page.command_count, 0);
CHECK_EL_MEMORY_ALIGN(producer_page.data_len, 4);
CHECK_EL_MEMORY_ALIGN(producer_page.data, 8);

CHECK_EL_MEMORY_ALIGN(producer_page.producer_idx, 0);
CHECK_EL_MEMORY_ALIGN(producer_page.consumer_idx, 4);
CHECK_EL_MEMORY_ALIGN(producer_page.async_ctx, 8);

CHECK_EL_MEMORY_ALIGN(consumer_page.command_response, 4096 * 500 + 0);
CHECK_EL_MEMORY_RELATIVE_OFFSET(consumer_page.command_response, consumer_page.data_len, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(consumer_page.data_len, consumer_page.data, 4);

CHECK_EL_MEMORY_ALIGN(consumer_page.producer_idx, 4096 * 500 + 0);
CHECK_EL_MEMORY_RELATIVE_OFFSET(consumer_page.producer_idx, consumer_page.consumer_idx, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(consumer_page.consumer_idx, consumer_page.async_ctx, 4);

CHECK_EL_MEMORY_ALIGN(info_page.major_version, 4096 * 500 * 2 + 0);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.major_version, info_page.minor_version, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.minor_version, info_page.revision, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.revision, info_page.version_string, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.version_string, info_page.is_proxy_ready, 240);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.is_proxy_ready, info_page.is_vendor_scope, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.is_vendor_scope, info_page.capabilities, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.capabilities, info_page.product_name, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.product_name, info_page.serial_number, 160);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.serial_number, info_page.firmware_version, 160);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.firmware_version, info_page.device_dap_buffer_size, 20);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.device_dap_buffer_size, info_page.enable_vendor_command, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.enable_vendor_command, info_page.vendor_outstanding_window, 4);
CHECK_EL_MEMORY_RELATIVE_OFFSET(info_page.vendor_outstanding_window, info_page.vendor_control_request, 4);

struct el_ipc_context {
    el_memory_t        *shared_memory = nullptr;
    HANDLE              producer_event = nullptr;
    HANDLE              consumer_event = nullptr;
    async_event_context async_events = {};
};

inline bool is_in_vendor_scope(const el_ipc_context &ctx);

inline void produce_and_wait_consumer_response(const el_ipc_context &ctx, int command_count, int data_len)
{
    // The synchronous producer/consumer pages overlap the vendor command ring.
    // A synchronous request must never be written while the vendor scope is
    // active, otherwise the ring would be corrupted.
    if (is_in_vendor_scope(ctx)) {
        ctx.shared_memory->consumer_page.command_response = 0xFFFFFFFF; // invalid value
        return;
    }

    ctx.shared_memory->producer_page.command_count = command_count;
    ctx.shared_memory->producer_page.data_len      = data_len;

    ctx.shared_memory->consumer_page.command_response = 0xFFFFFFFF; // invalid value

    SetEvent(ctx.producer_event);

    WaitForSingleObject(ctx.consumer_event, INFINITE);
}

inline void set_consumer_status(const el_ipc_context &ctx, int status)
{
    ctx.shared_memory->consumer_page.command_response = status;
}

inline void set_vendor_scope_status(const el_ipc_context &ctx, bool is_vendor_scope)
{
    volatile LONG *ptr = (volatile LONG *)&ctx.shared_memory->info_page.is_vendor_scope;

    InterlockedExchange(ptr, is_vendor_scope ? 1 : 0);
}

inline bool is_in_vendor_scope(const el_ipc_context &ctx)
{
    volatile LONG *ptr = (volatile LONG *)&ctx.shared_memory->info_page.is_vendor_scope;

    return !!InterlockedCompareExchange(ptr, 0, 0);
}

inline void set_vendor_outstanding_window(const el_ipc_context &ctx, uint32_t window)
{
    volatile LONG *ptr = (volatile LONG *)&ctx.shared_memory->info_page.vendor_outstanding_window;

    InterlockedExchange(ptr, (LONG)window);
}

inline uint32_t get_vendor_outstanding_window(const el_ipc_context &ctx)
{
    volatile LONG *ptr = (volatile LONG *)&ctx.shared_memory->info_page.vendor_outstanding_window;

    return (uint32_t)InterlockedCompareExchange(ptr, 0, 0);
}

/**
 * @brief Request a vendor scope transition (RDDI side)
 *
 */
inline void set_vendor_control_request(const el_ipc_context &ctx, uint32_t command_type)
{
    volatile LONG *ptr = (volatile LONG *)&ctx.shared_memory->info_page.vendor_control_request;

    InterlockedExchange(ptr, (LONG)command_type);
    SetEvent(ctx.producer_event);
    SetEvent(ctx.async_events.command_consumer_event);
}

inline uint32_t get_vendor_control_request(const el_ipc_context &ctx)
{
    volatile LONG *ptr = (volatile LONG *)&ctx.shared_memory->info_page.vendor_control_request;

    return (uint32_t)InterlockedCompareExchange(ptr, 0, 0);
}

inline void clear_vendor_control_request(const el_ipc_context &ctx)
{
    volatile LONG *ptr = (volatile LONG *)&ctx.shared_memory->info_page.vendor_control_request;

    InterlockedExchange(ptr, 0);
}

/**
 * @brief Signal the start of an async session (RDDI side only)
 *
 * The async status flag must be set before calling this function.
 */
inline void async_client_connect(const el_ipc_context &ctx)
{
    ResetEvent(ctx.async_events.connect_closed_event);
    SetEvent(ctx.async_events.command_producer_event);
    SetEvent(ctx.producer_event);
}

/**
 * @brief Notify that the async session is closed (both sides)
 *
 * Can be used for a normal close (RDDI side) as well as for a force close
 * (PROXY side, e.g. socket error or user abort). Wakes up every thread
 * waiting on async events.
 */
inline void async_close_notify(const el_ipc_context &ctx)
{
    set_vendor_scope_status(ctx, false);
    SetEvent(ctx.async_events.connect_closed_event);
    SetEvent(ctx.async_events.command_producer_event);
    SetEvent(ctx.async_events.command_consumer_event);
    SetEvent(ctx.producer_event);
}

inline void async_buffer_init(const el_ipc_context &ctx)
{
    int i = 0;

    ctx.shared_memory->producer_page.consumer_idx = 0;
    ctx.shared_memory->producer_page.producer_idx = 0;
    ctx.shared_memory->consumer_page.consumer_idx = 0;
    ctx.shared_memory->consumer_page.producer_idx = 0;

    for (i = 0; i < EL_MAX_ASYNC_BUFFER_SIZE; i++) {
        ctx.shared_memory->consumer_page.async_ctx[i].buffer_status = BUFFER_IDLE;
    }

    for (i = 0; i < EL_MAX_ASYNC_BUFFER_SIZE; i++) {
        ctx.shared_memory->producer_page.async_ctx[i].buffer_status = BUFFER_IDLE;
    }
}

/**
 * @brief Get the next async buffer slot
 *
 * This function is used to obtain a buffer slot, and when the operation on
 * the slot is complete, set_async_buffer_status() must be called to
 * indicate that the slot has changed state.
 *
 * For a producer direction, a slot is available when it is BUFFER_IDLE, and
 * it must be set to BUFFER_IN_USE once it has been filled.
 * For a consumer direction, a slot is available when it is BUFFER_IN_USE,
 * and it must be set back to BUFFER_IDLE once it has been consumed.
 *
 * @note Each direction must only be used by a single thread at a time (SPSC).
 *
 * @param[in] dir The direction of the target ring.
 * @param[out] target_idx The index of the acquired slot.
 * @param[out] out_ctx The acquired slot on ASYNC_BUFFER_OK.
 * @param[in] timeout_ms Time to wait for a slot to become available,
 *            INFINITE for an infinite wait and 0 for a single poll.
 * @return ASYNC_BUFFER_OK on success, ASYNC_BUFFER_TIMEOUT on timeout,
 *         ASYNC_BUFFER_CLOSED if the session is (being) closed.
 */
inline enum async_buffer_result get_next_async_buffer(const el_ipc_context      &ctx,
                                                      enum async_buffer_direction  dir,
                                                      uint32_t                    *target_idx,
                                                      struct async_memory_context **out_ctx,
                                                      uint32_t                     timeout_ms)
{
    struct async_memory_context *mem_ctx;
    HANDLE                       event[2] = { ctx.async_events.connect_closed_event };
    uint32_t                    *idx;
    uint32_t                    *status;
    DWORD                        ret;

    *out_ctx = NULL;

    switch (dir) {
        case COMMAND_PRODUCER:
            idx      = &ctx.shared_memory->producer_page.producer_idx;
            mem_ctx  = ctx.shared_memory->producer_page.async_ctx;
            event[1] = ctx.async_events.command_producer_event;
            break;
        case COMMAND_CONSUMER:
            idx      = &ctx.shared_memory->producer_page.consumer_idx;
            mem_ctx  = ctx.shared_memory->producer_page.async_ctx;
            event[1] = ctx.async_events.command_consumer_event;
            break;
        case RESPONSE_PRODUCER:
            idx      = &ctx.shared_memory->consumer_page.producer_idx;
            mem_ctx  = ctx.shared_memory->consumer_page.async_ctx;
            event[1] = ctx.async_events.response_producer_event;
            break;
        case RESPONSE_CONSUMER:
            idx      = &ctx.shared_memory->consumer_page.consumer_idx;
            mem_ctx  = ctx.shared_memory->consumer_page.async_ctx;
            event[1] = ctx.async_events.response_consumer_event;
            break;
        default:
            return ASYNC_BUFFER_CLOSED;
    }

    *target_idx = InterlockedExchangeAdd(idx, 1) % EL_MAX_ASYNC_BUFFER_SIZE;
    status      = &mem_ctx[*target_idx].buffer_status;

    uint32_t expected_status;
    if (dir == COMMAND_PRODUCER || dir == RESPONSE_PRODUCER)
        expected_status = BUFFER_IDLE;
    else
        expected_status = BUFFER_IN_USE;

    while (InterlockedCompareExchangeAcquire(status, 0, 0) != expected_status) {
        ret = WaitForMultipleObjects(2, event, FALSE, timeout_ms);
        if (ret == WAIT_OBJECT_0) {
            InterlockedDecrement(idx); // Undo the acquire operation
            return ASYNC_BUFFER_CLOSED;
        } else if (ret == WAIT_TIMEOUT) {
            InterlockedDecrement(idx); // Undo the acquire operation
            return ASYNC_BUFFER_TIMEOUT;
        }
    }

    if (!is_in_vendor_scope(ctx)) {
        InterlockedDecrement(idx); // Undo the acquire operation
        return ASYNC_BUFFER_CLOSED;
    }

    *out_ctx = &mem_ctx[*target_idx];
    return ASYNC_BUFFER_OK;
}

/**
 * @brief Set the async buffer status
 *
 * This function is used to indicate that the state of the corresponding slot
 * has changed. It may wake up the peer role that is waiting.
 *
 * @param dir The direction of the target ring.
 * @param status Target buffer status.
 * @param idx The index of the target slot.
 */
inline void set_async_buffer_status(const el_ipc_context &ctx, enum async_buffer_direction dir, enum async_buffer_status status, uint32_t idx)
{
    struct async_memory_context *mem_ctx;
    HANDLE                       event;

    switch (dir) {
        case COMMAND_PRODUCER:
            mem_ctx = ctx.shared_memory->producer_page.async_ctx;
            event   = ctx.async_events.command_consumer_event;
            break;
        case COMMAND_CONSUMER:
            mem_ctx = ctx.shared_memory->producer_page.async_ctx;
            event   = ctx.async_events.command_producer_event;
            break;
        case RESPONSE_PRODUCER:
            mem_ctx = ctx.shared_memory->consumer_page.async_ctx;
            event   = ctx.async_events.response_consumer_event;
            break;
        case RESPONSE_CONSUMER:
            mem_ctx = ctx.shared_memory->consumer_page.async_ctx;
            event   = ctx.async_events.response_producer_event;
            break;
        default:
            return;
    }

    InterlockedExchange((volatile LONG *)&mem_ctx[idx].buffer_status, (LONG)status);
    SetEvent(event);
}

#endif
