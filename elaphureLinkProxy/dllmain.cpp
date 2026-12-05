#include "pch.h"

#include "../common/git_info.hpp"

bool k_is_proxy_init = false;

struct WindowsVersionNumber k_windows_version_number;

#define DECLARE_DLL_FUNCTION(fn, type, dll) \
    auto fn = reinterpret_cast<type>(GetProcAddress(GetModuleHandleW(L##dll), #fn))

el_ipc_context &el_proxy_ipc();
HANDLE &el_proxy_shared_memory_handle();

inline void el_proxy_deinit();

inline void fill_el_version_string()
{
    strncpy_s(el_proxy_ipc().shared_memory->info_page.version_string,
              sizeof(el_proxy_ipc().shared_memory->info_page.version_string),
              EL_GIT_TAG_INFO,
              sizeof(el_proxy_ipc().shared_memory->info_page.version_string) - 1);
}

BOOL APIENTRY DllMain(HMODULE hModule,
                      DWORD   ul_reason_for_call,
                      LPVOID  lpReserved)
{
    switch (ul_reason_for_call) {
        case DLL_PROCESS_ATTACH:
            break;
        case DLL_THREAD_ATTACH:
            break;
        case DLL_THREAD_DETACH:
            break;
        case DLL_PROCESS_DETACH:
            el_proxy_deinit();
            break;
    }
    return TRUE;
}

inline void get_windows_version_number()
{
    constexpr LONG kStatusSuccess = 0L;
    DECLARE_DLL_FUNCTION(RtlGetVersion, LONG(WINAPI *)(PRTL_OSVERSIONINFOW), "ntdll.dll");
    if (!RtlGetVersion) {
        k_windows_version_number.major_version = 0;
        k_windows_version_number.build_number  = 0;
        return;
    }

    RTL_OSVERSIONINFOW ovi{ sizeof(ovi) };
    if (RtlGetVersion(&ovi) != kStatusSuccess) {
        k_windows_version_number.major_version = 0;
        k_windows_version_number.build_number  = 0;
        return;
    }

    k_windows_version_number.major_version = ovi.dwMajorVersion;
    k_windows_version_number.build_number  = ovi.dwBuildNumber;
}

PROXY_DLL_FUNCTION int el_proxy_init()
{
    if (k_is_proxy_init) {
        return 0;
    }
    el_proxy_shared_memory_handle() = CreateFileMapping(INVALID_HANDLE_VALUE,
                                               NULL,
                                               PAGE_READWRITE,
                                               0,
                                               EL_SHARED_MEMORY_SIZE,
                                               EL_SHARED_MEMORY_NAME);
    if (nullptr == el_proxy_shared_memory_handle() || INVALID_HANDLE_VALUE == el_proxy_shared_memory_handle()) {
        return -1;
    }


    void *ptr = MapViewOfFile(el_proxy_shared_memory_handle(),
                              FILE_MAP_ALL_ACCESS,
                              0,
                              0,
                              EL_SHARED_MEMORY_SIZE);

    el_proxy_ipc().shared_memory = static_cast<el_memory_t *>(ptr);

    if (nullptr == el_proxy_ipc().shared_memory) {
        return -1;
    }

    el_proxy_ipc().producer_event = CreateEvent(NULL,
                                   FALSE, // auto reset
                                   FALSE,
                                   EL_EVENT_PRODUCER_NAME);

    el_proxy_ipc().consumer_event = CreateEvent(NULL,
                                   FALSE, // auto reset
                                   FALSE,
                                   EL_EVENT_CONSUMER_NAME);


    el_proxy_ipc().async_events.command_producer_event
        = CreateEvent(NULL,
                      FALSE, // auto reset
                      FALSE,
                      EL_EVENT_ASYNC_COMMAND_PRODUCER_NAME);

    el_proxy_ipc().async_events.command_consumer_event
        = CreateEvent(NULL,
                      FALSE, // auto reset
                      FALSE,
                      EL_EVENT_ASYNC_COMMAND_CONSUMER_NAME);

    el_proxy_ipc().async_events.response_producer_event
        = CreateEvent(NULL,
                      FALSE, // auto reset
                      FALSE,
                      EL_EVENT_ASYNC_RESPONSE_PRODUCER_NAME);

    el_proxy_ipc().async_events.response_consumer_event
        = CreateEvent(NULL,
                      FALSE, // auto reset
                      FALSE,
                      EL_EVENT_ASYNC_RESPONSE_CONSUMER_NAME);

    el_proxy_ipc().async_events.connect_closed_event
        = CreateEvent(NULL,
                      TRUE, // manual reset !
                      FALSE,
                      EL_EVENT_ASYNC_CONNECT_CLOSED_NAME);


    if (nullptr == el_proxy_ipc().producer_event || nullptr == el_proxy_ipc().consumer_event
        || INVALID_HANDLE_VALUE == el_proxy_ipc().producer_event
        || INVALID_HANDLE_VALUE == el_proxy_ipc().consumer_event
        || INVALID_HANDLE_VALUE == el_proxy_ipc().async_events.command_producer_event
        || INVALID_HANDLE_VALUE == el_proxy_ipc().async_events.command_consumer_event
        || INVALID_HANDLE_VALUE == el_proxy_ipc().async_events.response_producer_event
        || INVALID_HANDLE_VALUE == el_proxy_ipc().async_events.response_consumer_event
        || INVALID_HANDLE_VALUE == el_proxy_ipc().async_events.connect_closed_event) {
        return -1;
    }

    fill_el_version_string();

    get_windows_version_number();

    k_is_proxy_init = true;

    return 0;
}

PROXY_DLL_FUNCTION void el_proxy_change_config(struct el_proxy_config *config)
{
    if (!k_is_proxy_init) {
        if (el_proxy_init())
            return;
    }

    el_proxy_ipc().shared_memory->info_page.enable_vendor_command = config->enable_vendor_command;
}

inline void el_proxy_deinit()
{
    CloseHandle(el_proxy_ipc().producer_event);
    CloseHandle(el_proxy_ipc().consumer_event);
    CloseHandle(el_proxy_ipc().async_events.command_producer_event);
    CloseHandle(el_proxy_ipc().async_events.command_consumer_event);
    CloseHandle(el_proxy_ipc().async_events.response_producer_event);
    CloseHandle(el_proxy_ipc().async_events.response_consumer_event);
    CloseHandle(el_proxy_ipc().async_events.connect_closed_event);
    if (el_proxy_ipc().shared_memory != nullptr)
        UnmapViewOfFile(el_proxy_ipc().shared_memory);
    CloseHandle(el_proxy_shared_memory_handle());
}