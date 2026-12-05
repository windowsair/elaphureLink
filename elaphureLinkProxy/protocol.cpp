/**
 * @file protocol.cpp
 * @author windowsair (msdn_01@sina.com)
 * @brief elaphureLink protocol process
 *
 * @copyright BSD-2-Clause
 *
 */
#include "pch.h"

#include <array>
#include <cstring>
#include <deque>
#include <vector>

#include "SocketClient.hpp"
#include "protocol.hpp"


void SocketClient::set_keep_alive()
{
    if (k_windows_version_number.major_version < 10) {
        return;
    } else if (k_windows_version_number.major_version == 10 && k_windows_version_number.build_number < 16299) {
        // windows10 1709 build number:  16299
        return;
    }

    //int ret;

    int enable_keepalive = 1;

    int keepalive_idle_time_secs       = 20;
    int keepalive_strobe_interval_secs = 5; // resend interval time
    int num_keepalive_strobes          = 5; // retry count

    // TODO: return value?
    setsockopt(socket_.get()->native_handle(), SOL_SOCKET, SO_KEEPALIVE, (char *)&enable_keepalive, sizeof(enable_keepalive));
    setsockopt(socket_.get()->native_handle(), IPPROTO_TCP, TCP_KEEPCNT, (char *)&num_keepalive_strobes, sizeof(num_keepalive_strobes));
    setsockopt(socket_.get()->native_handle(), IPPROTO_TCP, TCP_KEEPIDLE, (char *)&keepalive_idle_time_secs, sizeof(keepalive_idle_time_secs));
    setsockopt(socket_.get()->native_handle(), IPPROTO_TCP, TCP_KEEPINTVL, (char *)&keepalive_strobe_interval_secs, sizeof(keepalive_strobe_interval_secs));
}

void SocketClient::do_handshake()
{
    el_request_handshake_t req;
    req.el_link_identifier = htonl(EL_LINK_IDENTIFIER);
    req.command            = htonl(EL_COMMAND_HANDSHAKE);
    req.el_proxy_version   = htonl(EL_DAP_VERSION);

    asio::error_code ec;
    asio::write(get_socket(), asio::buffer(&req, sizeof(req)), ec);
    if (ec) {
        notify_connection_status(false, ec.message());
        close();
        return;
    }

    // get response
    el_response_handshake_t res;

    size_t n = asio::read(get_socket(),
                          asio::buffer(&res, sizeof(res)),
                          asio::transfer_exactly(sizeof(res)),
                          ec);
    if (ec) {
        notify_connection_status(false, ec.message());
        close();
        return;
    }

    if (ntohl(res.el_link_identifier) != EL_LINK_IDENTIFIER) {
        notify_connection_status(false, "connect failed: unexpected identifier");
        close();
        return;
    }

    if (ntohl(req.command) != EL_COMMAND_HANDSHAKE) {
        notify_connection_status(false, "connect failed: unexpected command");
        close();
        return;
    }

    return get_device_info();
}

void SocketClient::get_device_info()
{
    // get device info
    std::array<char, 1500> info_res_buffer;


    auto get_dap_info = [&](std::array<uint8_t, 2> buf) {
        asio::error_code ec;
        asio::write(get_socket(), asio::buffer(buf), asio::transfer_exactly(2), ec);
        if (ec) {
            notify_connection_status(false, ec.message());
            close();
            return false;
        }

        get_socket().read_some(asio::buffer(info_res_buffer), ec);
        //asio::read(get_socket(), asio::buffer(info_res_buffer), asio::transfer_all(), ec);
        if (ec) {
            notify_connection_status(false, ec.message());
            close();
            return false;
        }

        assert(info_res_buffer[0] == 0x00); // command
        assert(info_res_buffer[1] >= 1);    // len

        return true;
    };

    if (!get_dap_info({ 0x00, 0x02 })) { // Product Name
        return;
    }
    int len = info_res_buffer[1];
    memcpy(&(ipc_.shared_memory->info_page.product_name), &info_res_buffer[2], len);



    if (!get_dap_info({ 0x00, 0x03 })) { // Serial Number
        return;
    }
    len = info_res_buffer[1];
    memcpy(&(ipc_.shared_memory->info_page.serial_number), &info_res_buffer[2], len);

    if (!get_dap_info({ 0x00, 0x04 })) { // CMSIS-DAP Protocol Version(firmware version)
        return;
    }
    len = info_res_buffer[1];
    memcpy(&(ipc_.shared_memory->info_page.firmware_version), &info_res_buffer[2], len);

    if (!get_dap_info({ 0x00, 0xF0 })) { // Capabilities
        return;
    }
    len = info_res_buffer[1];
    assert(len == 1 || len == 2);
    memcpy(&(ipc_.shared_memory->info_page.capabilities), &info_res_buffer[2], len);


    ipc_.shared_memory->info_page.is_vendor_scope           = false;
    ipc_.shared_memory->info_page.vendor_outstanding_window = 1;
    ipc_.shared_memory->info_page.vendor_control_request    = 0;
    ResetEvent(ipc_.producer_event);
    ipc_.shared_memory->info_page.is_proxy_ready = 1;
    notify_connection_status(true, "connect succeeded");
    return do_data_process();
}

bool SocketClient::do_vendor_scope_control_transaction(uint32_t command_type)
{
    auto fail = [this](const char *message) {
        ipc_.shared_memory->consumer_page.data_len = 0;
        set_consumer_status(ipc_, 0xFF);
        clear_vendor_control_request(ipc_);
        SetEvent(ipc_.consumer_event);
        set_running_status(false, message);
        close();
        return false;
    };

    if (get_vendor_control_request(ipc_) != command_type) {
        return fail("unexpected vendor control request");
    }

    const uint32_t request_len = ipc_.shared_memory->producer_page.data_len;
    if (request_len < EL_VENDOR_COMMAND_HEADER_SIZE || request_len > EL_ASYNC_BUFFER_DATA_SIZE) {
        return fail("invalid vendor control request");
    }

    std::vector<uint8_t> request(request_len);
    memcpy(request.data(), ipc_.shared_memory->producer_page.data, request_len);

    asio::error_code ec;
    asio::write(get_socket(), asio::buffer(request), ec);
    if (ec) {
        return fail(ec.message().c_str());
    }

    uint8_t header[EL_VENDOR_COMMAND_HEADER_SIZE];
    asio::read(get_socket(), asio::buffer(header, sizeof(header)), asio::transfer_all(), ec);
    if (ec) {
        return fail(ec.message().c_str());
    }

    const uint16_t payload_len = ((uint16_t)header[2] << 8) | header[3];
    if (payload_len > EL_ASYNC_BUFFER_DATA_SIZE - EL_VENDOR_COMMAND_HEADER_SIZE) {
        return fail("vendor control response too long");
    }

    std::vector<uint8_t> response(EL_VENDOR_COMMAND_HEADER_SIZE + payload_len);
    memcpy(response.data(), header, EL_VENDOR_COMMAND_HEADER_SIZE);

    if (payload_len) {
        asio::read(get_socket(),
                   asio::buffer(response.data() + EL_VENDOR_COMMAND_HEADER_SIZE, payload_len),
                   asio::transfer_all(),
                   ec);
        if (ec) {
            return fail(ec.message().c_str());
        }
    }

    ipc_.shared_memory->consumer_page.data_len = (uint32_t)response.size();
    memcpy(ipc_.shared_memory->consumer_page.data, response.data(), response.size());
    set_consumer_status(ipc_, response[1]);

    clear_vendor_control_request(ipc_);
    SetEvent(ipc_.consumer_event);

    if (command_type == EL_VENDOR_CMD_VENDOR_SCOPE_EXIT) {
        set_vendor_scope_status(ipc_, false);
    }

    return true;
}

bool SocketClient::do_vendor_session()
{
    auto fail = [this](const char *message) {
        set_running_status(false, message);
        close();
        return false;
    };

    auto forward_vendor_response = [this](const uint8_t *frame, size_t frame_len) {
        if (frame_len < EL_VENDOR_COMMAND_HEADER_SIZE ||
            frame_len > EL_ASYNC_BUFFER_DATA_SIZE)
            return false;

        uint32_t                     idx;
        struct async_memory_context *mem_ctx;
        if (get_next_async_buffer(ipc_, RESPONSE_PRODUCER, &idx, &mem_ctx, 1000) !=
            ASYNC_BUFFER_OK)
            return false;

        mem_ctx->length = (int32_t)frame_len;
        memcpy(mem_ctx->data, frame, frame_len);
        set_async_buffer_status(ipc_, RESPONSE_PRODUCER, BUFFER_IN_USE, idx);
        return true;
    };

    int  in_flight      = 0;
    bool exit_requested = false;

    while (is_running_ && is_in_vendor_scope(ipc_)) {
        const uint32_t control = get_vendor_control_request(ipc_);
        if (control == EL_VENDOR_CMD_VENDOR_SCOPE_EXIT) {
            exit_requested = true;
        } else if (control) {
            return fail("unexpected vendor control request");
        }

        if (!exit_requested) {
            uint32_t window = get_vendor_outstanding_window(ipc_);
            if (window < 1)
                window = 1;
            if (window > EL_VENDOR_HOST_MAX_OUTSTANDING)
                window = EL_VENDOR_HOST_MAX_OUTSTANDING;

            // Try to send new request
            while (in_flight < (int)window) {
                uint32_t                     idx;
                struct async_memory_context *mem_ctx;
                const auto                   result =
                    get_next_async_buffer(ipc_, COMMAND_CONSUMER, &idx, &mem_ctx, 0);
                if (result == ASYNC_BUFFER_TIMEOUT)
                    break;
                if (result != ASYNC_BUFFER_OK)
                    return fail("vendor command ring closed");

                if (mem_ctx->length < EL_VENDOR_COMMAND_HEADER_SIZE ||
                    mem_ctx->length > EL_ASYNC_BUFFER_DATA_SIZE ||
                    mem_ctx->data[0] != EL_VENDOR_COMMAND_PREFIX) {
                    set_async_buffer_status(ipc_, COMMAND_CONSUMER, BUFFER_IDLE, idx);
                    return fail("invalid vendor command");
                }

                asio::error_code ec;
                asio::write(get_socket(), asio::buffer(mem_ctx->data, mem_ctx->length), ec);
                set_async_buffer_status(ipc_, COMMAND_CONSUMER, BUFFER_IDLE, idx);
                if (ec)
                    return fail(ec.message().c_str());

                in_flight++;
            }
        }

        if (exit_requested && in_flight == 0) {
            return do_vendor_scope_control_transaction(EL_VENDOR_CMD_VENDOR_SCOPE_EXIT);
        }

        // Try to get any pending/done response
        if (in_flight > 0) {
            asio::error_code ec;
            uint8_t          header[EL_VENDOR_COMMAND_HEADER_SIZE];
            asio::read(get_socket(), asio::buffer(header, sizeof(header)), asio::transfer_all(), ec);
            if (ec) {
                return fail(ec.message().c_str());
            }

            const uint16_t payload_len = ((uint16_t)header[2] << 8) | header[3];
            if (payload_len > EL_ASYNC_BUFFER_DATA_SIZE - EL_VENDOR_COMMAND_HEADER_SIZE) {
                return fail("invalid vendor response");
            }

            std::vector<uint8_t> frame(EL_VENDOR_COMMAND_HEADER_SIZE + payload_len);
            memcpy(frame.data(), header, EL_VENDOR_COMMAND_HEADER_SIZE);

            if (payload_len) {
                asio::read(get_socket(),
                           asio::buffer(frame.data() + EL_VENDOR_COMMAND_HEADER_SIZE, payload_len),
                           asio::transfer_all(),
                           ec);
                if (ec) {
                    return fail(ec.message().c_str());
                }
            }

            if (!forward_vendor_response(frame.data(), frame.size())) {
                return fail("vendor response ring closed");
            }

            if (frame[1] != EL_VENDOR_STATUS_PENDING) {
                in_flight--;
            }

            continue;
        }

        // No command is in flight. Try to get a new request.
        const DWORD wait_result =
            WaitForSingleObject(ipc_.async_events.command_consumer_event, INFINITE);
        if (!is_running_)
            return false;
        if (wait_result == WAIT_FAILED)
            return fail("waiting for vendor command failed");
        if (wait_result != WAIT_OBJECT_0)
            return fail("unexpected vendor command wait result");

        continue;

    }

    if (is_running_) {
        set_running_status(false, "vendor scope closed unexpectedly");
        close();
    }

    return false;
}

void SocketClient::do_data_process()
{
    asio::error_code          ec;
    std::array<uint8_t, 1500> res_buffer;
    int                       data_len;

    auto handle_vendor_control = [this](bool &has_vendor_control) {
        has_vendor_control = false;

        auto control = get_vendor_control_request(ipc_);
        if (!control)
            return true;

        has_vendor_control = true;
        if (control != EL_VENDOR_CMD_VENDOR_SCOPE_ENTER) {
            set_running_status(false, "Unexpected vendor control request");
            close();
            return false;
        }

        return do_vendor_scope_control_transaction(control);
    };

    DWORD socket_timeout_ms = 60000;
    setsockopt(get_socket().native_handle(), SOL_SOCKET, SO_RCVTIMEO, (const char *)&socket_timeout_ms, sizeof(socket_timeout_ms));
    setsockopt(get_socket().native_handle(), SOL_SOCKET, SO_SNDTIMEO, (const char *)&socket_timeout_ms, sizeof(socket_timeout_ms));

    for (;;) {
        if (!is_running_) {
            return;
        }

        // vendor scope process
        if (is_in_vendor_scope(ipc_)) {
            if (!do_vendor_session()) {
                return; // has error
            }
            continue;
        }

        const DWORD wait_result = WaitForSingleObject(ipc_.producer_event, INFINITE);
        if (!is_running_) {
            return; // socket close
        }

        if (wait_result == WAIT_FAILED) {
            set_running_status(false, "Waiting for producer event failed");
            close();
            return;
        }

        bool has_vendor_control;
        if (!handle_vendor_control(has_vendor_control))
            return;
        if (has_vendor_control || is_in_vendor_scope(ipc_))
            continue;

        // A control transaction uses the synchronous page while the ring is
        // inactive. Ignore any stale producer wake-up left by such a
        // transaction instead of sending the control frame as a DAP request.
        if (ipc_.shared_memory->producer_page.command_count == 0)
            continue;

        asio::write(get_socket(),
                    asio::buffer(&(ipc_.shared_memory->producer_page.data), ipc_.shared_memory->producer_page.data_len),
                    ec);
        if (ec) {
            set_running_status(false, ec.message());
            close();
            return;
        }

        // step2: receive response
        data_len = get_socket().read_some(asio::buffer(res_buffer), ec);
        if (ec) {
            set_running_status(false, ec.message());
            close();
            return;
        }

        //// FIXME: verify response data length

        // step3: parse response
        uint8_t *p        = res_buffer.data();
        int      count    = *p == ID_DAP_ExecuteCommands ? *(p + 1) : 1;
        bool     out_flag = false;

        if (*p == ID_DAP_ExecuteCommands) { // skip header
            p += 2;
        }

        for (; count > 0; count--) {
            switch (*p) {
                case ID_DAP_Connect: {
                    p += 2;
                    break;
                }
                case ID_DAP_Disconnect: {
                    p += 2;
                    break;
                }

                case ID_DAP_TransferConfigure: {
                    p += 2;
                    set_consumer_status(ipc_, DAP_RES_OK); // FIXME: check response status?
                    break;
                }
                case ID_DAP_Transfer: {
                    int transfer_count = (int)*++p;
                    int status         = (int)*++p;
                    p++; // point to data

                    if (transfer_count != ipc_.shared_memory->producer_page.command_count) {
                        out_flag = true;

                        set_consumer_status(ipc_, DAP_RES_FAULT);
                        break;
                    }

                    set_consumer_status(ipc_, status);
                    if (status != DAP_RES_OK) {
                        // not OK
                        out_flag = true;
                        break;
                    }

                    int remain_data_len = data_len - (p - res_buffer.data());
                    assert(remain_data_len % 4 == 0); // FIXME: close and clean up
                    ipc_.shared_memory->consumer_page.data_len = remain_data_len;
                    memcpy(ipc_.shared_memory->consumer_page.data, p, remain_data_len);

                    break;
                }

                case ID_DAP_TransferBlock: {
                    p++;
                    const int transfer_count = ((*(p + 1)) << 8) | (*p);
                    p += 2;

                    const int status = *p++;


                    if (transfer_count != ipc_.shared_memory->producer_page.command_count) {
                        // FIXME:
                        out_flag = true;

                        set_consumer_status(ipc_, DAP_RES_FAULT);
                        break;
                    }

                    set_consumer_status(ipc_, status);
                    if (status != DAP_RES_OK && status != DAP_RES_FAULT) {
                        // not OK
                        out_flag = true;
                        break;
                    }

                    const int remain_data_len = data_len - (p - res_buffer.data());
                    assert(remain_data_len % 4 == 0); // FIXME:
                    ipc_.shared_memory->consumer_page.data_len = remain_data_len;
                    memcpy(ipc_.shared_memory->consumer_page.data, p, remain_data_len);

                    break;
                }

                case ID_DAP_WriteABORT: {
                    if (*(p + 1) != 0) { // status code
                        set_consumer_status(ipc_, DAP_RES_FAULT);
                        out_flag = true;
                    } else {
                        set_consumer_status(ipc_, DAP_RES_OK);
                    }

                    break;
                }

                case ID_DAP_ResetTarget: {
                    int status = *(p + 1);
                    p += 3;

                    set_consumer_status(ipc_, status == 0 ? DAP_RES_OK : DAP_RES_ERROR);
                    break;
                }
                case ID_DAP_SWJ_Pins: {
                    ipc_.shared_memory->consumer_page.data_len = 1;
                    ipc_.shared_memory->consumer_page.data[0]  = *(p + 1);
                    set_consumer_status(ipc_, DAP_RES_OK);
                    p += 2;
                    break;
                }
                case ID_DAP_JTAG_Sequence: {
                    if (*(p + 1) != 0) { // status code
                        set_consumer_status(ipc_, DAP_RES_FAULT);
                        out_flag = true;
                        break;
                    }

                    p += 2;

                    const int remain_data_len = data_len - (p - res_buffer.data());
                    if (remain_data_len != ipc_.shared_memory->producer_page.command_count) {
                        out_flag = true;
                        set_consumer_status(ipc_, DAP_RES_FAULT);
                        break;
                    }
                    ipc_.shared_memory->consumer_page.data_len = remain_data_len;
                    memcpy(ipc_.shared_memory->consumer_page.data, p, remain_data_len);

                    set_consumer_status(ipc_, DAP_RES_OK);
                    break;
                }

                case ID_DAP_JTAG_Configure: {
                    int status = *(p + 1);
                    p += 2;

                    set_consumer_status(ipc_, status == 0 ? DAP_RES_OK : DAP_RES_ERROR);
                    break;
                }

                case ID_DAP_SWJ_Clock: {
                    p += 2;
                    break;
                }
                case ID_DAP_SWJ_Sequence: {
                    int status = *(p + 1);
                    p += 2;

                    set_consumer_status(ipc_, status == 0 ? DAP_RES_OK : DAP_RES_ERROR);
                    break;
                }
                case ID_DAP_SWD_Configure: {
                    p += 2;
                    break;
                }
                case EL_VENDOR_COMMAND_PREFIX: {
                    // Vendor command response on the sync channel. Currently
                    // no vendor command is issued on this channel, but keep
                    // the parser tolerant instead of dropping the connection.
                    int status = *(p + 1);
                    p += 2;

                    set_consumer_status(ipc_, status == 0 ? DAP_RES_OK : DAP_RES_ERROR);
                    break;
                }
                default:
                    close();
                    return;
            }

            if (out_flag)
                break;
        }

        if (out_flag) {
            // set out_command invalid
        }

        // step4: notify
        SetEvent(ipc_.consumer_event);
    }
}
