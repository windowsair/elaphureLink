/**
 * @file ElaphureLinkRDDIContext.h
 * @author windowsair (msdn_01@sina.com)
 * @brief elaphureLinkRDDI global context type
 *
 * @copyright BSD-2-Clause
 *
 */
#pragma once

#include "pch.h"

#include <cstdint>
#include <atomic>
#include <string>
#include <vector>

class ElaphureLinkRDDIContext
{
    public:
    ElaphureLinkRDDIContext()
        : shared_memory_handle_(nullptr), async_ipc_available_(false)
    {
        rddi_handle_ = -1; // invalid handle

        debug_port_    = PORT_SWD;
        debug_clock_   = 1 * 1000 * 1000; // 1MHz
        is_master_     = true;
        is_SWJ_enable_ = true;

        is_swo_enable_ = false;
        swo_baudrate_  = 0;
    }

    using command_key_t   = std::string;
    using command_value_t = std::string;
    void set_debug_configure(const std::string &key, const std::string &value);
    void set_debug_configure_from_list(std::vector<std::pair<command_key_t, command_value_t>> &commandList);

    enum RDDI_HANDLE_ENUM {
        INVALID_RDDI_HANDLE_NUM = -1,
    };

    void set_rddi_handle(RDDIHandle value)
    {
        rddi_handle_ = value;
    }

    RDDIHandle get_rddi_handle()
    {
        return rddi_handle_;
    }

    int get_debug_clock()
    {
        return debug_clock_;
    }

    std::vector<uint32_t> &get_dap_idcode_list()
    {
        return idcode_list_;
    }

    bool is_swd_debug_port()
    {
        return debug_port_ == PORT_SWD;
    }

    enum DEBUG_PORT_MODE {
        PORT_SWD  = 0,
        PORT_JTAG = 1
    };

    // ipc
    auto &get_mem()
    {
        return ipc_.shared_memory;
    }

    auto &ipc()
    {
        return ipc_;
    }

    auto &get_mem_handle()
    {
        return shared_memory_handle_;
    }

    void set_async_ipc_available(bool val)
    {
        async_ipc_available_ = val;
    }

    auto async_ipc_available()
    {
        return async_ipc_available_;
    }

    auto &vendor_outstanding()
    {
        return vendor_outstanding_;
    }

    auto &vendor_failed()
    {
        return vendor_failed_;
    }

    private:
    // ipc
    el_ipc_context ipc_;
    HANDLE         shared_memory_handle_;
    bool           async_ipc_available_;
    // vendor async session state
    std::atomic<uint32_t> vendor_outstanding_{ 0 };
    std::atomic<bool>     vendor_failed_{ false };

    private:
    RDDIHandle rddi_handle_;
    // basic setting
    DEBUG_PORT_MODE debug_port_;
    int             debug_clock_;
    bool            is_SWJ_enable_;
    bool            is_master_;

    // swo setting
    bool        is_swo_enable_;
    int         swo_baudrate_;
    std::string swo_transport_;

    // info
    std::vector<uint32_t> idcode_list_;
};

extern ElaphureLinkRDDIContext kContext;
