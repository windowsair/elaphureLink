#include "pch.h"
#include "ElaphureLinkRDDIContext.h"

#include "../common/git_info.hpp"


ElaphureLinkRDDIContext kContext;

inline int  el_rddi_init();
inline void el_rddi_deinit();

inline int el_is_version_not_equal()
{
    return !(strcmp(kContext.get_mem()->info_page.version_string, EL_GIT_TAG_INFO) == 0);
}


BOOL APIENTRY DllMain(HMODULE hModule,
                      DWORD   ul_reason_for_call,
                      LPVOID  lpReserved)
{
    switch (ul_reason_for_call) {
        case DLL_PROCESS_ATTACH:
            if (el_rddi_init() == FALSE) {
                return FALSE;
            }
            if (el_is_version_not_equal()) {
                EL_SHOW_WARNING_MSG_BOX(
                    "Driver version mismatch.\n Please reinstall the elaphureLink driver!",
                    "elaphureLink Warning");
                break;
            }
            break;
        case DLL_THREAD_ATTACH:
            break;
        case DLL_THREAD_DETACH:
            break;
        case DLL_PROCESS_DETACH:
            el_rddi_deinit();
            break;
    }

    return TRUE;
}

inline bool el_open_async_events()
{
    struct async_event_context ctx = { 0 };

    ctx.command_producer_event  = OpenEvent(EVENT_ALL_ACCESS, FALSE, EL_EVENT_ASYNC_COMMAND_PRODUCER_NAME);
    ctx.command_consumer_event  = OpenEvent(EVENT_ALL_ACCESS, FALSE, EL_EVENT_ASYNC_COMMAND_CONSUMER_NAME);
    ctx.response_producer_event = OpenEvent(EVENT_ALL_ACCESS, FALSE, EL_EVENT_ASYNC_RESPONSE_PRODUCER_NAME);
    ctx.response_consumer_event = OpenEvent(EVENT_ALL_ACCESS, FALSE, EL_EVENT_ASYNC_RESPONSE_CONSUMER_NAME);
    ctx.connect_closed_event    = OpenEvent(EVENT_ALL_ACCESS, FALSE, EL_EVENT_ASYNC_CONNECT_CLOSED_NAME);

    if (!ctx.command_producer_event ||
        !ctx.command_consumer_event ||
        !ctx.response_producer_event ||
        !ctx.response_consumer_event ||
        !ctx.connect_closed_event) {
        // The proxy does not provide the async IPC channel.
        if (ctx.command_producer_event)
            CloseHandle(ctx.command_producer_event);
        if (ctx.command_consumer_event)
            CloseHandle(ctx.command_consumer_event);
        if (ctx.response_producer_event)
            CloseHandle(ctx.response_producer_event);
        if (ctx.response_consumer_event)
            CloseHandle(ctx.response_consumer_event);
        if (ctx.connect_closed_event)
            CloseHandle(ctx.connect_closed_event);
        return false;
    }

    kContext.ipc().async_events = ctx;
    return true;
}

inline int el_rddi_init()
{
    kContext.get_mem_handle() = OpenFileMapping(FILE_MAP_ALL_ACCESS,
                                             FALSE,
                                             EL_SHARED_MEMORY_NAME);

    if (nullptr == kContext.get_mem_handle() ||
        INVALID_HANDLE_VALUE == kContext.get_mem_handle()) {
        return FALSE;
    }

    void *ptr = MapViewOfFile(kContext.get_mem_handle(),
                              FILE_MAP_ALL_ACCESS,
                              0,
                              0,
                              EL_SHARED_MEMORY_SIZE);

    kContext.get_mem() = static_cast<el_memory_t *>(ptr);
    if (nullptr == kContext.get_mem()) {
        return FALSE;
    }


    kContext.ipc().producer_event = OpenEvent(EVENT_ALL_ACCESS,
                                 FALSE,
                                 EL_EVENT_PRODUCER_NAME);

    if (nullptr == kContext.ipc().producer_event
        || INVALID_HANDLE_VALUE == kContext.ipc().producer_event) {
        return FALSE;
    }

    kContext.ipc().consumer_event = OpenEvent(EVENT_ALL_ACCESS,
                                 FALSE,
                                 EL_EVENT_CONSUMER_NAME);

    if (nullptr == kContext.ipc().consumer_event
        || INVALID_HANDLE_VALUE == kContext.ipc().consumer_event) {
        return FALSE;
    }

    kContext.set_async_ipc_available(el_open_async_events());

    return TRUE;
}

inline void close_async_events()
{
    if (kContext.ipc().async_events.command_producer_event)
        CloseHandle(kContext.ipc().async_events.command_producer_event);
    if (kContext.ipc().async_events.command_consumer_event)
        CloseHandle(kContext.ipc().async_events.command_consumer_event);
    if (kContext.ipc().async_events.response_producer_event)
        CloseHandle(kContext.ipc().async_events.response_producer_event);
    if (kContext.ipc().async_events.response_consumer_event)
        CloseHandle(kContext.ipc().async_events.response_consumer_event);
    if (kContext.ipc().async_events.connect_closed_event)
        CloseHandle(kContext.ipc().async_events.connect_closed_event);
    kContext.ipc().async_events = { 0 };
}

void el_rddi_deinit()
{
    CloseHandle(kContext.ipc().producer_event);
    CloseHandle(kContext.ipc().consumer_event);
    if (kContext.get_mem() != nullptr)
        UnmapViewOfFile(kContext.get_mem());
    CloseHandle(kContext.get_mem_handle());
    close_async_events();
}
