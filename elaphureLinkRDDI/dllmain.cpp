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

    return TRUE;
}

void el_rddi_deinit()
{
    CloseHandle(kContext.ipc().producer_event);
    CloseHandle(kContext.ipc().consumer_event);
    if (kContext.get_mem() != nullptr)
        UnmapViewOfFile(kContext.get_mem());
    CloseHandle(kContext.get_mem_handle());
}
