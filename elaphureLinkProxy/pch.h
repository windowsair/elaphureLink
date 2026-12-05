#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "proxy_export.hpp"
#include "ipc_common.hpp"
#include "dap.hpp"
#include "el_command.h"

extern bool k_is_proxy_init;

struct WindowsVersionNumber {
    ULONG major_version;
    ULONG build_number;
};
extern WindowsVersionNumber k_windows_version_number;

struct el_proxy_config {
    uint8_t enable_vendor_command;
};
