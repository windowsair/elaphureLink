/**
 * @file rddi_dap.cpp
 * @author windowsair (msdn_01@sina.com)
 * @brief Handles the main interface for RDDI
 *
 * @copyright BSD-2-Clause
 *
 */
#include "pch.h"

#include <cassert>
#include <atomic>
#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <array>

#include "ElaphureLinkRDDIContext.h"
#include "RddiSession.h"

#define EL_FORCE_DEBUGBREAK 0

#if (EL_FORCE_DEBUGBREAK == 1)
#define EL_DEBUG_BREAK() __debugbreak()
#else
#define EL_DEBUG_BREAK()
#endif

#define DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))

inline const uint8_t k_dap_reg_offset_map[] = {
    0x00, 0x04, 0x08, 0x0C, // for DP_0x0, DP_0x4, DP_0x8, DP_0xC
    0x01, 0x05, 0x09, 0x0D, // for AP_0x0, AP_0x4, AP_0x8, AP_0xC  ---> this field set APnDP
};

RDDI_FUNC int RDDI_Open(RDDIHandle *pHandle, const void *pDetails)
{
    EL_DEBUG_BREAK();

    if (kContext.get_rddi_handle() != -1) {
        // already open
        return RDDI_TOOMANYCONNECTIONS;
    }

    if (!kContext.get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }

    if (pHandle == nullptr) {
        return RDDI_BADARG;
    }

    if (*pHandle == kContext.get_rddi_handle()) {
        // already open
        return RDDI_TOOMANYCONNECTIONS;
    }

    const RDDIHandle handle = rddi_session_table().open(&kContext);
    if (handle == 0) {
        // already open
        return RDDI_TOOMANYCONNECTIONS;
    }

    *pHandle = handle;
    kContext.set_rddi_handle(handle);

    // Reset to default state to prevent false wake up
    ResetEvent(kContext.ipc().consumer_event);
    ResetEvent(kContext.ipc().producer_event);

    // TODO: context status clean up

    return RDDI_SUCCESS;
}

RDDI_FUNC int RDDI_Close(RDDIHandle handle)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!rddi_session_table().close(handle)) {
        return RDDI_INVHANDLE;
    }

    if (ctx->get_rddi_handle() == handle) {
        ctx->set_rddi_handle(-1); // set invalid handle
    }

    // TODO: context status clean up

    return RDDI_SUCCESS;
}

RDDI_FUNC int RDDI_GetLastError(int *pError, char *pDetails, size_t detailsLen)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC void RDDI_SetLogCallback(RDDIHandle handle, RDDILogCallback pfn, void *context, int maxLogLevel)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
}

RDDI_FUNC int DAP_GetInterfaceVersion(const RDDIHandle handle, int *version)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_Configure(const RDDIHandle handle, const char *configFileName)
{
    EL_DEBUG_BREAK();

    if (to_rddi_ctx(handle) == nullptr) {
        return RDDI_INVHANDLE;
    }
    assert(configFileName == nullptr);
    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_Connect(const RDDIHandle handle, RDDI_DAP_CONN_DETAILS *pConnDetails)
{
    EL_DEBUG_BREAK();

    if (to_rddi_ctx(handle) == nullptr) {
        return RDDI_INVHANDLE;
    }

    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_Disconnect(const RDDIHandle handle)
{
    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_GetSupportedOptimisationLevel(const RDDIHandle handle, int *level)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_GetNumberOfDAPs(const RDDIHandle handle, int *noOfDAPs)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_GetDAPIDList(const RDDIHandle handle, int *DAP_ID_Array, size_t sizeOfArray)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_ReadReg(const RDDIHandle handle, const int DAP_ID, const int regID, int *value)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!ctx->get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }

    const uint16_t reg_high = regID >> 16;
    const uint16_t reg_low  = regID & 0xFFFF;

    assert(reg_high == 0 || reg_high == 1 || reg_high == 3);


    assert(reg_low < 8 || reg_low == 16 || reg_low == 17);
    if (reg_low == 16 || reg_low == 17) {
        __debugbreak();
    }

    uint8_t transfer_request = k_dap_reg_offset_map[reg_low] | 0x2; // read register

    std::vector<uint8_t> res_array = {
        ID_DAP_Transfer,
        static_cast<uint8_t>(DAP_ID),
        1, // transfer count
        transfer_request
    };

    memcpy(&(ctx->get_mem()->producer_page.data), res_array.data(), res_array.size());

    produce_and_wait_consumer_response(ctx->ipc(),
                                       1, res_array.size());

    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK
        || ctx->get_mem()->consumer_page.data_len != 4) {
        return RDDI_INTERNAL_ERROR;
    }

    memcpy(value, ctx->get_mem()->consumer_page.data, 4);

    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_WriteReg(const RDDIHandle handle, const int DAP_ID, const int regID, const int value)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!ctx->get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }


    assert((regID & 0xFFFF) <= 8 || (regID & 0xFFFF) == 16 || (regID & 0xFFFF) == 17);
    assert((regID & DAP_REG_RnW) == 0); // write register

    uint8_t reg_address = regID & 0xFF;
    if (reg_address == 16 || reg_address == 17) {
        __debugbreak(); // FIXME: this case
    }

    const uint8_t *data = reinterpret_cast<const uint8_t *>(&value);

    if (reg_address == DAP_REG_DP_ABORT) {
        std::vector<uint8_t> res_array = {
            ID_DAP_WriteABORT,
            static_cast<uint8_t>(DAP_ID),
            data[0], data[1], data[2], data[3] // data
        };

        memcpy(&(ctx->get_mem()->producer_page.data), res_array.data(), res_array.size());
        produce_and_wait_consumer_response(ctx->ipc(),
                                           1, res_array.size()); // 1: transfer count

        if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
            return RDDI_INTERNAL_ERROR;
        }

        return RDDI_SUCCESS;
    }

    uint8_t transfer_request = k_dap_reg_offset_map[reg_address];

    constexpr int command_length = 8;

    std::vector<uint8_t> res_array = {
        ID_DAP_Transfer,
        static_cast<uint8_t>(DAP_ID),
        1, // transfer count
        transfer_request,
        data[0], data[1], data[2], data[3] // data
    };

    memcpy(&(ctx->get_mem()->producer_page.data), res_array.data(), command_length);

    produce_and_wait_consumer_response(ctx->ipc(),
                                       1, command_length); // 1: transfer count

    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
        return RDDI_INTERNAL_ERROR;
    }

    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_RegAccessBlock(const RDDIHandle handle, const int DAP_ID, const int numRegs,
                                 const int *regIDArray, int *dataArray)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!ctx->get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }

    enum TransferRequestEnum : uint8_t {
        APnDP       = UINT8_C(0x1),
        RnW         = UINT8_C(0x2),
        Value_Match = UINT8_C(0x10),
        Match_Mask  = UINT8_C(0x20)
    };


    std::vector<int> read_reg_index_array;

    constexpr int transfer_version_transfer_count_index = 0x2;
    constexpr int transfer_version_array_initial_length = 3;

    std::vector<uint8_t> dap_transfer_array = {
        ID_DAP_Transfer, static_cast<uint8_t>(DAP_ID),
        0x00 // transfer count (this field should be modify later)  <------ transfer_version_transfer_count_index
    };

    /*
     * xxxx 17 xxxx
     * 17 xxxxx
     * 17
     * xxxx 17 xxxx 17 xxxx
     * xxxx 17
     * 17 xxxx 17
     * 17 xxxx 17 xxxx
     * 17 17 17 ----> evil.....
     */

    constexpr int execute_version_command_num_index    = 0x1;
    constexpr int execute_version_array_initial_length = 11;

    auto set_dap_transfer_array_with_retry = [&](uint16_t retry_count) {
        const uint8_t *p_retry_count = reinterpret_cast<const uint8_t *>(&retry_count);

        dap_transfer_array.clear();
        dap_transfer_array = {
            ID_DAP_ExecuteCommands, 0x02, //  <--- execute_version_command_num_index

            ID_DAP_TransferConfigure,
            0x00,                               // idle cycles
            p_retry_count[0], p_retry_count[1], // WAIT Retry
            p_retry_count[0], p_retry_count[1], // Match Retry

            ID_DAP_Transfer, static_cast<uint8_t>(DAP_ID),
            0x00 // transfer count (this field should be modify later)  // <------ execute_version_transfer_count_index
            // ...Add data here
        };
    };

    constexpr int execute_version_transfer_count_index = 0xA;


    // return 0: OK
    auto start_request_and_get_response = [&](int transfer_count, int read_register_command_count) -> int {
        memcpy(&(ctx->get_mem()->producer_page.data), dap_transfer_array.data(), dap_transfer_array.size());
        produce_and_wait_consumer_response(ctx->ipc(),
                                           transfer_count, dap_transfer_array.size());

        if (ctx->get_mem()->consumer_page.command_response == DAP_RES_FAULT) {
            return RDDI_DAP_DP_STICKY_ERR;
        } else if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
            return RDDI_INTERNAL_ERROR;
        }

        if (read_register_command_count == 0) {
            return 0; // nothing to read
        }

        if (ctx->get_mem()->consumer_page.data_len != read_register_command_count * 4) {
            return RDDI_INTERNAL_ERROR;
        }

        assert(read_reg_index_array.size() == read_register_command_count);
        const int *p_res_data = reinterpret_cast<const int *>(ctx->get_mem()->consumer_page.data);
        for (int j = 0; j < read_register_command_count; j++) {
            int index        = read_reg_index_array[j];
            dataArray[index] = p_res_data[j];
        }

        return 0;
    };

    int i = 0;
    int ret;

    while (i <= numRegs) { // Note the boundary conditions
        // split `DAP_REG_MATCH_RETRY`
        int dap_transfer_command_count  = 0; // uint8_t
        int read_register_command_count = 0;

        read_reg_index_array.clear();

        for (; i < numRegs; i++) {
            const uint32_t regID    = regIDArray[i];
            const uint16_t reg_high = regID >> 16;
            const uint16_t reg_low  = regID & 0xFFFF;

            assert(reg_high != 2); // 0, 1, 3
            assert(reg_low <= 8 || reg_low == DAP_REG_MATCH_RETRY || reg_low == DAP_REG_MATCH_MASK);

            if (reg_low == DAP_REG_MATCH_RETRY) {
                break;
            } else if (reg_low == DAP_REG_MATCH_MASK) {
                // Write Match Mask (instead of Register)
                dap_transfer_command_count++;

                const int      value_to_match   = dataArray[i];
                const uint8_t *p_value_to_match = reinterpret_cast<const uint8_t *>(&value_to_match);

                dap_transfer_array.insert(dap_transfer_array.end(),
                                          { Match_Mask,
                                            p_value_to_match[0], p_value_to_match[1], p_value_to_match[2], p_value_to_match[3] });
                // This case is essentially a write operation.

            } else if (reg_high == (DAP_REG_RnW | DAP_REG_WaitForValue) >> 16) {
                // Value Match Read
                dap_transfer_command_count++;

                const int      value_to_match   = dataArray[i];
                const uint8_t *p_value_to_match = reinterpret_cast<const uint8_t *>(&value_to_match);

                dap_transfer_array.insert(dap_transfer_array.end(),
                                          { static_cast<uint8_t>(k_dap_reg_offset_map[reg_low] | Value_Match | RnW),
                                            p_value_to_match[0], p_value_to_match[1], p_value_to_match[2], p_value_to_match[3] });
                // The case is a read operation, but with an implied write. No value is sent in the response.

            } else {
                dap_transfer_command_count++;

                if (reg_high & (DAP_REG_RnW >> 16)) {
                    // read reg
                    read_register_command_count++;
                    read_reg_index_array.push_back(i);

                    dap_transfer_array.push_back(
                        k_dap_reg_offset_map[reg_low] | RnW);
                } else {
                    // write reg
                    int            write_value   = dataArray[i];
                    const uint8_t *p_write_value = reinterpret_cast<uint8_t *>(&write_value);

                    dap_transfer_array.insert(dap_transfer_array.end(),
                                              { k_dap_reg_offset_map[reg_low],
                                                p_write_value[0], p_write_value[1], p_write_value[2], p_write_value[3] });
                }
            }
        }


        if (i < numRegs) {
            // okay, we meet a `DAP_REG_MATCH_RETRY` request

            if (dap_transfer_array[0] == ID_DAP_Transfer && dap_transfer_array.size() == transfer_version_array_initial_length) { // case 1
                // nothing to send

                // just reset transfer array
                ;
            } else if (dap_transfer_array[0] == ID_DAP_ExecuteCommands && dap_transfer_array.size() == execute_version_array_initial_length) { // case 2
                // After reset the transfer array, no data has been added
                // We met `DAP_REG_MATCH_RETRY` request again!

                // just send `DAP_TransferConfigure` command.
                dap_transfer_array[execute_version_command_num_index] = 0x1; //  Only one command needs to be sent
                dap_transfer_array.resize(8);                                // length of `DAP_ExecuteCommands` + `DAP_TransferConfigure` (2+6)
                if ((ret = start_request_and_get_response(0, 0)) != 0) {
                    return ret;
                }

            } else if (dap_transfer_array[0] == ID_DAP_Transfer) { // case 3
                // Already have some of the DAP_transfer data. Send them.
                dap_transfer_array[transfer_version_transfer_count_index] = dap_transfer_command_count;
                if ((ret = start_request_and_get_response(dap_transfer_command_count, read_register_command_count)) != 0) {
                    return ret;
                }

            } else [[likely]] { // case 4
                // Transfer `DAP_TransferConfigure` and `DAP_Transfer` together

                dap_transfer_array[execute_version_transfer_count_index] = dap_transfer_command_count; // `DAP_Transfer`: transfer_count
                if ((ret = start_request_and_get_response(dap_transfer_command_count, read_register_command_count)) != 0) {
                    return ret;
                }
            }

            // reset dap transfer array
            const uint16_t retry_count = static_cast<uint16_t>(dataArray[i]);
            set_dap_transfer_array_with_retry(retry_count);

        } else [[likely]] { // i == numRegs
            // When the above iteration is finished, or when the last command is `DAP_REG_MATCH_RETRY`, we will come here

            assert(dap_transfer_array.size() != 0);
            if (dap_transfer_array[0] == ID_DAP_Transfer) [[likely]] {
                dap_transfer_array[transfer_version_transfer_count_index] = dap_transfer_command_count;
            } else { // ID_DAP_ExecuteCommands
                // check command count
                if (dap_transfer_array.size() == execute_version_array_initial_length) {
                    // same as case2
                    dap_transfer_array[execute_version_command_num_index] = 1; //  Only one command needs to be sent
                    dap_transfer_array.resize(8);                              // length of `DAP_ExecuteCommands` + `DAP_TransferConfigure` (2+6)
                } else {
                    dap_transfer_array[execute_version_command_num_index]    = 2;                          // `DAP_TransferConfigure` + `DAP_Transfer`
                    dap_transfer_array[execute_version_transfer_count_index] = dap_transfer_command_count; // `DAP_Transfer`: transfer count
                }
            }

            if ((ret = start_request_and_get_response(dap_transfer_command_count, read_register_command_count)) != 0) {
                return ret;
            }

            // It's already the last transmission
        }

        i++;
    }

    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_RegWriteBlock(const RDDIHandle handle, const int DAP_ID, const int numRegs,
                                const int *regIDArray, const int *dataArray)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_RegReadBlock(const RDDIHandle handle, const int DAP_ID, const int numRegs,
                               const int *regIDArray, int *dataArray)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_RegWriteRepeat(const RDDIHandle handle, const int DAP_ID, const int numRepeats,
                                 const int regID, const int *dataArray)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!ctx->get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }

    const uint16_t reg_high = regID >> 16;
    const uint16_t reg_low  = regID & 0xFFFF;

    assert(reg_high == 0);

    assert(reg_low < 8 || reg_low == 16 || reg_low == 17);
    if (reg_low == 16 || reg_low == 17) {
        __debugbreak();
    }

    uint8_t transfer_request = k_dap_reg_offset_map[reg_low]; // write register

    int16_t        transfer_count   = 0;
    const uint8_t *p_transfer_count = reinterpret_cast<const uint8_t *>(&transfer_count);


    std::vector<uint8_t> req_array = {
        ID_DAP_TransferBlock,
        static_cast<uint8_t>(DAP_ID),
        0x00, 0x00, // transfer count
        transfer_request
    };

    constexpr int header_length = 5;
    assert(req_array.size() == header_length);

    constexpr int max_transmit_one_time = (1400 - 5) / 4; // 1400 MTU
    for (int i = 0; i < numRepeats; i += max_transmit_one_time) {
        transfer_count = (std::min)(max_transmit_one_time, numRepeats - i);
        assert(transfer_count != 0);
        req_array[2] = p_transfer_count[0];
        req_array[3] = p_transfer_count[1];
        // copy data to buffer
        memcpy(&(ctx->get_mem()->producer_page.data), req_array.data(), header_length);
        memcpy(&(ctx->get_mem()->producer_page.data[header_length]), &dataArray[i], 4 * transfer_count);

        produce_and_wait_consumer_response(ctx->ipc(), transfer_count, header_length + 4 * transfer_count);

        if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
            return RDDI_INTERNAL_ERROR;
        }
    }


    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_RegReadRepeat(const RDDIHandle handle, const int DAP_ID, const int numRepeats,
                                const int regID, int *dataArray)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!ctx->get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }

    const uint16_t reg_high = regID >> 16;
    const uint16_t reg_low  = regID & 0xFFFF;

    assert(reg_high == 0);
    assert(numRepeats * 4 < 1400 - 5); // 1400 MTU


    assert(reg_low < 8 || reg_low == 16 || reg_low == 17);
    if (reg_low == 16 || reg_low == 17) {
        __debugbreak();
    }

    uint8_t transfer_request = k_dap_reg_offset_map[reg_low] | 0x2; // read register

    const uint16_t transfer_count = numRepeats;
    assert(numRepeats <= 0xFFFF);
    const uint8_t *p_transfer_count = reinterpret_cast<const uint8_t *>(&transfer_count);

    std::vector<uint8_t> req_array = {
        ID_DAP_TransferBlock,
        static_cast<uint8_t>(DAP_ID),
        p_transfer_count[0], p_transfer_count[1], // transfer count
        transfer_request
    };

    memcpy(&(ctx->get_mem()->producer_page.data), req_array.data(), req_array.size());

    produce_and_wait_consumer_response(ctx->ipc(),
                                       numRepeats, req_array.size());

    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK
        || ctx->get_mem()->consumer_page.data_len != numRepeats * 4) {
        return RDDI_INTERNAL_ERROR;
    }

    memcpy(dataArray, ctx->get_mem()->consumer_page.data, 4 * numRepeats);

    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_RegReadWaitForValue(const RDDIHandle handle, const int DAP_ID, const int numRepeats,
                                      const int regID, const int *mask, const int *requiredValue)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_Target(const RDDIHandle handle, const char *request_str, char *resp_str,
                         const int resp_len)
{
    //EL_TODO_IMPORTANT
    if (resp_str)
        resp_str[0] = '\0';
    return RDDI_SUCCESS;
}

RDDI_FUNC int DAP_DefineSequence(const RDDIHandle handle, const int seqID, void *seqDef)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_RunSequence(const RDDIHandle handle, const int seqID, void *seqInData, void *seqOutData)
{
    //EL_TODO_IMPORTANT
    __debugbreak();
    return 8204;
}

// This function will check the num of hardware debugger that connected to the PC.
RDDI_FUNC int CMSIS_DAP_Detect(const RDDIHandle handle, int *noOfIFs)
{
    EL_DEBUG_BREAK();

    if (to_rddi_ctx(handle) == nullptr) {
        return RDDI_INVHANDLE;
    }

    // we have only one dap instance.
    *noOfIFs = 1;
    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_Identify(const RDDIHandle handle, int ifNo, int idNo, char *str, const int len)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!ctx->get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }

    assert(idNo == 2 || idNo == 3 || idNo == 4);
    assert(len > 0);
    int src_len;

    switch (idNo) {
        case 2:
            // port identify string, must include substring "CMSIS-DAP"
            src_len = strlen(ctx->get_mem()->info_page.product_name);
            strncpy_s(str, len, ctx->get_mem()->info_page.product_name, len - 1);
            break;
        case 3:
            // Serial No string
            src_len = strlen(ctx->get_mem()->info_page.serial_number);
            strncpy_s(str, len, ctx->get_mem()->info_page.serial_number, len - 1);
            break;
        case 4:
            // Firmware string
            src_len = strlen(ctx->get_mem()->info_page.firmware_version);
            strncpy_s(str, len, ctx->get_mem()->info_page.firmware_version, len - 1);
            break;
        default:
            break;
    }

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_ConfigureInterface(const RDDIHandle handle, int ifNo, char *str)
{
    // parse configure string like:
    // "Master=Y;Port=SW;SWJ=Y;Clock=10000000;Trace=Off;TraceBaudrate=0;TraceTransport=None;"

    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    const char *p = str;

    std::vector<std::pair<std::string, std::string>> command_list;

    int status  = 0;
    int key_len = 0, value_len = 0;
    while (*p != '\0') {
        switch (status) {
            case 0: // parse key
                if (*p == '=') {
                    status = 1;
                } else {
                    key_len++;
                }
                break;
            case 1: // parse value
                if (*p == ';') {
                    // "key=value;"
                    //  |   |_ p - value_len
                    //  |_____ p - key_len - value_len - 1
                    std::string value_str = std::string(p - value_len, value_len);
                    std::string key_str   = std::string(p - key_len - value_len - 1, key_len);
                    command_list.emplace_back(key_str, value_str);

                    // clean up
                    key_len   = 0;
                    value_len = 0;
                    status    = 0;
                } else {
                    value_len++;
                }
                break;
            default:
                break;
        }

        p++;
    }

    ctx->set_debug_configure_from_list(command_list);

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_ConfigureDAP(const RDDIHandle handle, const char *str)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    const char *p = str;
    std::string value_str, key_str;

    int status  = 0;
    int key_len = 0, value_len = 0;
    while (true) {
        switch (status) {
            case 0: // parse key
                if (*p == '=') {
                    status = 1;
                } else {
                    key_len++;
                }
                break;
            case 1: // parse value
                if (*p == '\0') {
                    // "key=value\0"
                    //  |   |_ p - value_len
                    //  |_____ p - key_len - value_len - 1
                    value_str = std::string(p - value_len, value_len);
                    key_str   = std::string(p - key_len - value_len - 1, key_len);
                } else {
                    value_len++;
                }
                break;
            default:
                break;
        }
        if (*p == '\0') {
            break;
        }
        p++;
    }

    ctx->set_debug_configure(key_str, value_str);

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_GetGUID(const RDDIHandle handle, int ifNo, char *str, const int len)
{
    EL_DEBUG_BREAK();

    if (to_rddi_ctx(handle) == nullptr) {
        return RDDI_INVHANDLE;
    }

    assert(ifNo == 0);

    sprintf_s(str, len, "elaphureLink"); // TODO: this field
    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_Capabilities(const RDDIHandle handle, int ifNo, int *cap_info)
{
    //EL_TODO TODO: check device caps
    EL_DEBUG_BREAK();

    if (to_rddi_ctx(handle) == nullptr) {
        return RDDI_INVHANDLE;
    }

    assert(ifNo == 0);

    *cap_info = INFO_CAPS_SWD; // TODO: other caps

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_DetectNumberOfDAPs(const RDDIHandle handle, int *noOfDAPs)
{
    //EL_TODO_IMPORTANT
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (!ctx->get_mem()->info_page.is_proxy_ready) {
        // proxy not ready
        return RDDI_FAILED;
    }

    // TODO: check device? // send configuration, and get the list of DAP

    // for JTAG
    if (!ctx->is_swd_debug_port()) {
        return rddi_cmsis_dap_probe_jtag_device(handle, noOfDAPs);
    }

    // for SWD
    constexpr int req_array_len = 45;
    constexpr int command_count = 10;

    std::array<uint8_t, req_array_len> req_array = {
        0x03,                                                 // DAP_Disconnect
        0x02, 0x01,                                           // DAP_Connect (SWD)
        0x11, 0x00, 0x00, 0x00, 0x00,                         // DAP_SWJ_Clock
        0x04, 0x00, 0x64, 0x00, 0x00, 0x00,                   // DAP_TransferConfigure
        0x13, 0x00,                                           // DAP_SWD_Configure
        0x12, 0x33, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // DAP_SWJ_Sequence (Reset sequence)
        0x12, 0x10, 0x9e, 0xe7,                               // DAP_SWJ_Sequence (JTAG-to-SWD switch)
        0x12, 0x33, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // DAP_SWJ_Sequence (Reset sequence)
        0x12, 0x08, 0x00,                                     // DAP_SWJ_Sequence (Idle sequence)
        0x05, 0x00, 0x01, 0x02,                               // DAP_Transfer     (Get IDCODE, see ADIv5 spec)
    };

    // set clock
    int clock = ctx->get_debug_clock();
    memcpy(&req_array[4], &clock, 4);

    // copy to buffer
    ctx->get_mem()->producer_page.data[0] = 0x7F;
    ctx->get_mem()->producer_page.data[1] = command_count;
    memcpy(&(ctx->get_mem()->producer_page.data[2]), req_array.data(), req_array_len);

    // start transfer!
    produce_and_wait_consumer_response(ctx->ipc(),
                                       1, // 1 for DAP_Transfer
                                       2 + req_array_len);

    // read response data
    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
        return RDDI_INTERNAL_ERROR; // FIXME: RDDI_FAIL
    }

    uint32_t *p_data  = reinterpret_cast<uint32_t *>(&(ctx->get_mem()->consumer_page.data[0]));
    uint32_t  idcode1 = *p_data;


    /// step2: resend idcode requset
    constexpr int resend_req_len       = 7;
    constexpr int resend_command_count = 2;

    std::array<uint8_t, resend_req_len> resend_req_array = {
        0x12, 0x08, 0x00,       // DAP_SWJ_Sequence (Idle sequence)
        0x05, 0x00, 0x01, 0x02, // DAP_Transfer     (Get IDCODE, see ADIv5 spec)
    };


    // copy to buffer
    ctx->get_mem()->producer_page.data[0] = 0x7F;
    ctx->get_mem()->producer_page.data[1] = resend_command_count;
    memcpy(&(ctx->get_mem()->producer_page.data[2]), resend_req_array.data(), resend_req_len);


    produce_and_wait_consumer_response(ctx->ipc(),
                                       1, // 1 for DAP_Transfer
                                       2 + resend_req_len);

    // read response
    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
        return RDDI_INTERNAL_ERROR;
    }

    uint32_t idcode2 = *p_data;

    if (idcode1 != idcode2) {
        return RDDI_INTERNAL_ERROR;
    }


    auto &idcode_list = ctx->get_dap_idcode_list();
    idcode_list.clear();
    idcode_list.push_back(idcode1);


    *noOfDAPs = 1; // for SWD device

    // FIXME: for multi-drop system

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_DetectDAPIDList(const RDDIHandle handle, int *DAP_ID_Array, size_t sizeOfArray)
{
    //EL_TODO_IMPORTANT
    EL_DEBUG_BREAK(); // TODO: JTAG

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }


    const auto &idcode_list = ctx->get_dap_idcode_list();

    auto sz = (std::min)(sizeOfArray, idcode_list.size());

    for (auto i = 0; i < sz; i++) {
        DAP_ID_Array[i] = idcode_list[i];
    }


    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_Commands(const RDDIHandle handle, int num, unsigned char **request, int *req_len,
                                 unsigned char **response, int *resp_len)
{
    ////EL_TODO
    //__debugbreak();
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    if (num != 1 || *req_len != 1 || *resp_len != 1) {
        return 8204;
    }

    uint8_t *command = request[0];

    if (command[0] != ID_DAP_ResetTarget) {
        return 8204;
    }

    // only process reset target now

    memcpy(&(ctx->get_mem()->producer_page.data), command, 1);

    produce_and_wait_consumer_response(ctx->ipc(),
                                       1, 1);

    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
        return RDDI_INTERNAL_ERROR;
    }

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_Disconnect()
{
    //EL_TODO
    //__debugbreak();
    return 8204;
}

RDDI_FUNC int DAP_SetCommTimeout()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_GetInterfaceVersion()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_ResetDAP()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_SWJ_Sequence(const RDDIHandle handle, int num, unsigned char *request)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    int nbytes = DIV_ROUND_UP(num, 8);

    // copy to buffer
    ctx->get_mem()->producer_page.data[0] = 0x12; // DAP_SWJ_Sequence
    ctx->get_mem()->producer_page.data[1] = num;
    memcpy(&(ctx->get_mem()->producer_page.data[2]), request, nbytes);

    produce_and_wait_consumer_response(ctx->ipc(), 1, 2 + nbytes);

    // read response
    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
        return RDDI_INTERNAL_ERROR;
    }

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_JTAG_Sequence()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_Atomic_Result()
{
    //EL_TODO
    //__debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_Atomic_Control()
{
    //EL_TODO
    //__debugbreak();
    return 8204;
}
RDDI_FUNC int CMSIS_DAP_WriteABORT()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_JTAG_GetIDCODEs()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_JTAG_GetIRLengths()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_Delay()
{
    //EL_TODO
    //__debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_SWJ_Pins(const RDDIHandle handle, unsigned char pinselect, unsigned char pinout, int *res, int wait)
{
    EL_DEBUG_BREAK();

    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);
    if (ctx == nullptr) {
        return RDDI_INVHANDLE;
    }

    constexpr int len = 3 + sizeof(int);
    std::array<uint8_t, len> req = {
        ID_DAP_SWJ_Pins, pinout, pinselect
    };

    memcpy(req.data() + 3, &wait, sizeof(int));
    memcpy(ctx->get_mem()->producer_page.data, req.data(), len);

    produce_and_wait_consumer_response(ctx->ipc(), 1, len);

    if (ctx->get_mem()->consumer_page.command_response != DAP_RES_OK) {
        return RDDI_INTERNAL_ERROR;
    }

    // If not support read pinout, then set res as 0xFFFFFFFF
    *res = ctx->get_mem()->consumer_page.data[0];

    return RDDI_SUCCESS;
}

RDDI_FUNC int CMSIS_DAP_SWJ_Clock()
{
    __debugbreak();
    return 8204;
}

RDDI_FUNC int CMSIS_DAP_ConfigureDebugger()
{
    //EL_TODO
    //__debugbreak();
    return 8204;
}

/* elaphureLink vendor command support */
static inline uint16_t el_htons(uint16_t netshort)
{
    return ((netshort >> 8) & 0xff) | ((netshort << 8) & 0xff00);
}

static constexpr DWORD kElVendorControlTimeoutMs = 2000;

static void el_vendor_update_outstanding_window(ElaphureLinkRDDIContext *ctx,
                                                const uint8_t           *res,
                                                int32_t                  length)
{
    // skip pending response
    if (length < 2 || res[1] == EL_VENDOR_STATUS_PENDING)
        return;

    if (ctx->vendor_outstanding() > 0)
        ctx->vendor_outstanding()--;

    if (res[1] == EL_VENDOR_STATUS_FAILED &&
        get_vendor_outstanding_window(ctx->ipc()) > EL_VENDOR_OUTSTANDING_DEFAULT_WINDOW) {
        ctx->vendor_failed() = true;
    }
}

/**
 * @brief Submit one vendor command to the async command buffer
 *
 */
static int el_async_command_submit(ElaphureLinkRDDIContext *ctx, const uint8_t *data, int length)
{
    if (length <= 0 || (size_t)length > EL_ASYNC_BUFFER_DATA_SIZE)
        return RDDI_INTERNAL_ERROR;

    if (ctx->vendor_failed())
        return RDDI_FAILED;

    uint32_t                     idx;
    struct async_memory_context *mem_ctx;

    auto res = get_next_async_buffer(ctx->ipc(), COMMAND_PRODUCER, &idx, &mem_ctx, INFINITE);
    if (res != ASYNC_BUFFER_OK)
        return RDDI_INTERNAL_ERROR;

    mem_ctx->length = length;
    memcpy(mem_ctx->data, data, length);

    ctx->vendor_outstanding()++;
    set_async_buffer_status(ctx->ipc(), COMMAND_PRODUCER, BUFFER_IN_USE, idx);

    return RDDI_SUCCESS;
}

static inline int el_check_vendor_command_handle(const RDDIHandle handle)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    if (ctx == nullptr)
        return RDDI_INVHANDLE;

    if (!ctx->async_ipc_available())
        return RDDI_INTERNAL_ERROR;

    return RDDI_SUCCESS;
}

RDDI_FUNC int el_vendor_command_supported(const RDDIHandle handle)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    if (ctx == nullptr)
        return RDDI_INVHANDLE;

    if (!ctx->async_ipc_available())
        return 0;

    if (!ctx->get_mem()->info_page.enable_vendor_command)
        return 0;

    return 1;
}

RDDI_FUNC int el_vendor_get_capability(const RDDIHandle handle, uint32_t *command_mask)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;

    if (!is_in_vendor_scope(ctx->ipc()) || !command_mask)
        return RDDI_BADARG;

    const std::array<uint8_t, 5> req = {
        EL_VENDOR_COMMAND_PREFIX,
        EL_VENDOR_CMD_CAPABILITY,
        0x00,
        0x01,
        0x00, // query capabilities of all commands
    };

    ret = el_async_command_submit(ctx, req.data(), (int)req.size());
    if (ret != RDDI_SUCCESS)
        return ret;

    uint32_t                     idx;
    struct async_memory_context *mem_ctx;

    ret = get_next_async_buffer(ctx->ipc(), RESPONSE_CONSUMER,
                                &idx, &mem_ctx, kElVendorControlTimeoutMs);
    if (ret != ASYNC_BUFFER_OK) {
        return RDDI_TIMEOUT;
    }

    const uint8_t *res         = mem_ctx->data;
    const int32_t  length      = mem_ctx->length;
    const uint16_t payload_len = length >= EL_VENDOR_COMMAND_HEADER_SIZE
                                     ? ((uint16_t)res[2] << 8) | res[3]
                                     : 0;

   const bool valid = (length == EL_VENDOR_COMMAND_HEADER_SIZE + payload_len) &&
                      payload_len >= 2 &&
                      res[0] == EL_VENDOR_COMMAND_PREFIX &&
                      res[1] == EL_VENDOR_STATUS_OK &&
                      res[4] == 0x00;

    if (valid) {
        uint32_t mask = 0;
        for (unsigned int command_type = 0; command_type < 32; command_type++) {
            const unsigned int byte_index = EL_VENDOR_CAPABILITY_BYTE_INDEX(command_type);
            if (1 + byte_index >= payload_len)
                break;

            if (res[5 + byte_index] & EL_VENDOR_CAPABILITY_BIT_MASK(command_type))
                mask |= 1UL << command_type;
        }
        *command_mask = mask;
    }

    el_vendor_update_outstanding_window(ctx, res, length);
    set_async_buffer_status(ctx->ipc(), RESPONSE_CONSUMER, BUFFER_IDLE, idx);
    return valid ? RDDI_SUCCESS : RDDI_INTERNAL_ERROR;
}

RDDI_FUNC int el_wait_async_result(const RDDIHandle handle, char *buffer,
                                   int max_length, int *res_len, unsigned int timeout_ms)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS) {
        return ret;
    }

    uint32_t                     idx;
    struct async_memory_context *mem_ctx;

    auto res = get_next_async_buffer(ctx->ipc(), RESPONSE_CONSUMER, &idx, &mem_ctx, timeout_ms);
    switch (res) {
        case ASYNC_BUFFER_OK:
            break;
        case ASYNC_BUFFER_TIMEOUT:
            return RDDI_TIMEOUT;
        case ASYNC_BUFFER_CLOSED:
        default:
            return RDDI_INTERNAL_ERROR;
    }

    *res_len = min(max_length, mem_ctx->length);
    memcpy(buffer, mem_ctx->data, *res_len);

    el_vendor_update_outstanding_window(ctx, mem_ctx->data, mem_ctx->length);
    set_async_buffer_status(ctx->ipc(), RESPONSE_CONSUMER, BUFFER_IDLE, idx);

    return RDDI_SUCCESS;
}

static int el_vendor_control_transaction(ElaphureLinkRDDIContext *ctx, uint8_t command_type,
                                         DWORD timeout_ms)
{
    const std::array<uint8_t, 4> req = {
        EL_VENDOR_COMMAND_PREFIX,
        command_type,
        0x00,
        0x00,
    };

    ResetEvent(ctx->ipc().consumer_event);
    ctx->get_mem()->consumer_page.command_response = 0xFFFFFFFF;
    ctx->get_mem()->consumer_page.data_len         = 0;

    ctx->get_mem()->producer_page.command_count = 0; // Force to use sync page
    ctx->get_mem()->producer_page.data_len      = static_cast<uint32_t>(req.size());
    memcpy(ctx->get_mem()->producer_page.data, req.data(), req.size());

    set_vendor_control_request(ctx->ipc(), command_type);

    if (WaitForSingleObject(ctx->ipc().consumer_event, timeout_ms) != WAIT_OBJECT_0)
        return RDDI_TIMEOUT;

    const uint32_t res_len = ctx->get_mem()->consumer_page.data_len;
    if (res_len < EL_VENDOR_COMMAND_HEADER_SIZE || res_len > EL_ASYNC_BUFFER_DATA_SIZE)
        return RDDI_INTERNAL_ERROR;

    const uint8_t *res = ctx->get_mem()->consumer_page.data;
    if (res[0] != EL_VENDOR_COMMAND_PREFIX || res[1] != EL_VENDOR_STATUS_OK)
        return RDDI_INTERNAL_ERROR;

    return RDDI_SUCCESS;
}

RDDI_FUNC int el_outstanding_configure(const RDDIHandle handle, uint16_t requested_window,
                                       uint16_t *current_window, uint16_t *max_window)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;
    if (!is_in_vendor_scope(ctx->ipc()))
        return RDDI_INTERNAL_ERROR;

    if (requested_window > EL_VENDOR_HOST_MAX_OUTSTANDING)
        requested_window = EL_VENDOR_HOST_MAX_OUTSTANDING;

    std::array<uint8_t, 4 + sizeof(requested_window)> req = {
        EL_VENDOR_COMMAND_PREFIX,
        EL_VENDOR_CMD_OUTSTANDING_CONFIGURE,
        0x00,
        0x02,
    };
    memcpy(&req[4], &requested_window, sizeof(requested_window));

    ret = el_async_command_submit(ctx, req.data(), (int)req.size());
    if (ret != RDDI_SUCCESS)
        return ret;

    // use loop to skip pending response
    for (;;) {
        uint32_t                     idx;
        struct async_memory_context *mem_ctx;

        auto res = get_next_async_buffer(ctx->ipc(), RESPONSE_CONSUMER, &idx, &mem_ctx,
                                         kElVendorControlTimeoutMs);
        if (res != ASYNC_BUFFER_OK)
            return RDDI_TIMEOUT;

        el_vendor_update_outstanding_window(ctx, mem_ctx->data, mem_ctx->length);

        if (mem_ctx->length == EL_VENDOR_COMMAND_HEADER_SIZE + 1 + 4 &&
            mem_ctx->data[0] == EL_VENDOR_COMMAND_PREFIX &&
            mem_ctx->data[1] == EL_VENDOR_STATUS_OK &&
            mem_ctx->data[2] == 0x00 &&
            mem_ctx->data[3] == 0x05 &&
            mem_ctx->data[4] == EL_VENDOR_CMD_OUTSTANDING_CONFIGURE) {
            const uint16_t current = (uint16_t)mem_ctx->data[5] | ((uint16_t)mem_ctx->data[6] << 8);
            const uint16_t maximum = (uint16_t)mem_ctx->data[7] | ((uint16_t)mem_ctx->data[8] << 8);

            if (current < EL_VENDOR_OUTSTANDING_DEFAULT_WINDOW ||
                maximum < EL_VENDOR_OUTSTANDING_DEFAULT_WINDOW ||
                current > maximum) {
                set_async_buffer_status(ctx->ipc(), RESPONSE_CONSUMER, BUFFER_IDLE, idx);
                return RDDI_INTERNAL_ERROR;
            }

            if (current_window)
                *current_window = current;
            if (max_window)
                *max_window = maximum;

            set_vendor_outstanding_window(ctx->ipc(), current);
            set_async_buffer_status(ctx->ipc(), RESPONSE_CONSUMER, BUFFER_IDLE, idx);
            return RDDI_SUCCESS;
        }

        if (mem_ctx->data[1] == EL_VENDOR_STATUS_PENDING) {
            set_async_buffer_status(ctx->ipc(), RESPONSE_CONSUMER, BUFFER_IDLE, idx);
            continue;
        }

        const bool command_failed = mem_ctx->length >= EL_VENDOR_COMMAND_HEADER_SIZE + 1 &&
                                    mem_ctx->data[0] == EL_VENDOR_COMMAND_PREFIX &&
                                    mem_ctx->data[1] == EL_VENDOR_STATUS_FAILED &&
                                    mem_ctx->data[4] == EL_VENDOR_CMD_OUTSTANDING_CONFIGURE;
        set_async_buffer_status(ctx->ipc(), RESPONSE_CONSUMER, BUFFER_IDLE, idx);
        return command_failed ? RDDI_FAILED : RDDI_INTERNAL_ERROR;
    }
}

RDDI_FUNC int el_vendor_scope_enter(const RDDIHandle handle)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;

    if (is_in_vendor_scope(ctx->ipc()))
        return RDDI_INTERNAL_ERROR;

    ret = el_vendor_control_transaction(ctx, EL_VENDOR_CMD_VENDOR_SCOPE_ENTER,
                                        kElVendorControlTimeoutMs);
    if (ret != RDDI_SUCCESS)
        return ret;

    async_buffer_init(ctx->ipc());
    ctx->vendor_outstanding() = 0;
    ctx->vendor_failed()      = false;
    set_vendor_outstanding_window(ctx->ipc(), EL_VENDOR_OUTSTANDING_DEFAULT_WINDOW);
    set_vendor_scope_status(ctx->ipc(), true);
    async_client_connect(ctx->ipc());

    return RDDI_SUCCESS;
}

RDDI_FUNC int el_vendor_scope_exit(const RDDIHandle handle)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;

    // Retire every submitted command before requesting scope exit.
    ret = RDDI_SUCCESS;
    while (is_in_vendor_scope(ctx->ipc()) && ctx->vendor_outstanding() > 0) {
        uint32_t                     idx;
        struct async_memory_context *mem_ctx;

        auto res = get_next_async_buffer(ctx->ipc(), RESPONSE_CONSUMER, &idx, &mem_ctx, INFINITE);
        if (res != ASYNC_BUFFER_OK) {
            ret = RDDI_INTERNAL_ERROR;
            break;
        }

        el_vendor_update_outstanding_window(ctx, mem_ctx->data, mem_ctx->length);
        set_async_buffer_status(ctx->ipc(), RESPONSE_CONSUMER, BUFFER_IDLE, idx);
    }

    if (ret == RDDI_SUCCESS && is_in_vendor_scope(ctx->ipc())) {
        ret = el_vendor_control_transaction(ctx, EL_VENDOR_CMD_VENDOR_SCOPE_EXIT, INFINITE);
    }

    ctx->vendor_failed()      = false;
    ctx->vendor_outstanding() = 0;
    set_vendor_outstanding_window(ctx->ipc(), EL_VENDOR_OUTSTANDING_DEFAULT_WINDOW);
    set_vendor_scope_status(ctx->ipc(), false);
    return ret;
}

RDDI_FUNC int el_flash_syscall_exec(const RDDIHandle handle, uint32_t r0,
                                    uint32_t r1, uint32_t r2, uint32_t r3,
                                    uint32_t pc, uint32_t sb, uint32_t sp,
                                    uint32_t lr)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;

    std::array<uint8_t, 4 + 4 * 8> req = {
        EL_VENDOR_COMMAND_PREFIX,
        EL_VENDOR_CMD_FLASHOS_EXECUTE,
        0x00,
        0x20,
    };

    memcpy(req.data() + 4, &r0, sizeof(uint32_t));
    memcpy(req.data() + 8, &r1, sizeof(uint32_t));
    memcpy(req.data() + 12, &r2, sizeof(uint32_t));
    memcpy(req.data() + 16, &r3, sizeof(uint32_t));
    memcpy(req.data() + 20, &pc, sizeof(uint32_t));
    memcpy(req.data() + 24, &sb, sizeof(uint32_t));
    memcpy(req.data() + 28, &sp, sizeof(uint32_t));
    memcpy(req.data() + 32, &lr, sizeof(uint32_t));

    return el_async_command_submit(ctx, req.data(), (int)req.size());
}

RDDI_FUNC int el_flash_program_page(const RDDIHandle handle,
                                    uint8_t          is_last_chunk,
                                    uint32_t         addr,
                                    uint32_t         flash_size,
                                    uint32_t         length,
                                    void            *data)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;

    if (length > 0 && data == nullptr)
        return RDDI_BADARG;

    const size_t header_len = is_last_chunk ? 4 + 1 + 4 * 2 : 4 + 1;
    if ((size_t)length > EL_ASYNC_BUFFER_DATA_SIZE - header_len)
        return RDDI_INTERNAL_ERROR;

    std::vector<uint8_t> req(header_len + (size_t)length, 0);
    req[0] = EL_VENDOR_COMMAND_PREFIX;
    req[1] = EL_VENDOR_CMD_FLASHOS_PROGRAM_PAGE;

    const size_t payload_len = header_len - 4 + (size_t)length;
    req[2] = (uint8_t)(payload_len >> 8);
    req[3] = (uint8_t)(payload_len & 0xFF);

    if (is_last_chunk) {
        req[4] = EL_VENDOR_PROGRAM_PAGE_LAST_DATA;
        memcpy(req.data() + 5, &addr, sizeof(addr));
        memcpy(req.data() + 9, &flash_size, sizeof(flash_size));
    }

    if (length > 0) {
        memcpy(req.data() + header_len, data, length);
    }

    return el_async_command_submit(ctx, req.data(), (int)req.size());
}

RDDI_FUNC int el_flash_erase_sector(const RDDIHandle handle, uint32_t addr, uint32_t size)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;

    constexpr int            len = 4 + 2 * sizeof(uint32_t);
    std::array<uint8_t, len> req = {
        EL_VENDOR_COMMAND_PREFIX,
        EL_VENDOR_CMD_FLASHOS_ERASE_SECTOR,
        0x00,
        0x08,
    };

    memcpy(&req[4], &addr, 4);
    memcpy(&req[8], &size, 4);

    return el_async_command_submit(ctx, req.data(), (int)req.size());
}

RDDI_FUNC int el_flash_algorithm_load(const RDDIHandle handle,
                                      uint32_t         algorithm_addr,
                                      uint32_t         break_pointer_addr,
                                      uint32_t         stack_pointer_addr,
                                      uint32_t         static_base_addr,
                                      uint32_t         program_page_addr,
                                      uint32_t         blank_check_addr,
                                      uint32_t         erase_sector_addr,
                                      uint32_t         ram_buffer_addr,
                                      uint8_t          val_empty,
                                      const void      *data,
                                      int              length)
{
    ElaphureLinkRDDIContext *ctx = to_rddi_ctx(handle);

    int ret = el_check_vendor_command_handle(handle);
    if (ret != RDDI_SUCCESS)
        return ret;

    if (length <= 0)
        return RDDI_INTERNAL_ERROR;

    constexpr size_t first_header_len = 4 + 4 + 4 + sizeof(el_vendor_flashos_description_t);
    constexpr size_t next_header_len  = 4 + 4 + 4;

    size_t offset = 0;
    while (offset < length) {
        const bool   first      = (offset == 0);
        const size_t header_len = first ? first_header_len : next_header_len;

        size_t       chunk     = (size_t)length - offset;
        const size_t max_chunk = EL_ASYNC_BUFFER_DATA_SIZE - header_len;
        if (chunk > max_chunk)
            chunk = max_chunk;
        if (chunk == 0)
            return RDDI_INTERNAL_ERROR;

        const bool last = (offset + chunk) == (size_t)length;

        std::vector<uint8_t> req(header_len + chunk, 0);
        req[0] = EL_VENDOR_COMMAND_PREFIX;
        req[1] = EL_VENDOR_CMD_FLASHOS_LOAD_ALGORITHM;

        const uint16_t payload_len = (uint16_t)(header_len - 4 + chunk);
        const uint16_t be_len      = el_htons(payload_len);
        memcpy(&req[2], &be_len, sizeof(be_len));

        req[4] = 0;
        if (first)
            req[4] |= EL_VENDOR_LOAD_ALGORITHM_DESCRIPTION_PRESENT;
        if (last)
            req[4] |= EL_VENDOR_LOAD_ALGORITHM_LAST_DATA;

        const uint32_t load_address = algorithm_addr + (uint32_t)offset;
        memcpy(&req[8], &load_address, sizeof(load_address));

        size_t pos = 12;
        if (first) {
            el_vendor_flashos_description_t desc = {};
            desc.break_pointer_address           = break_pointer_addr;
            desc.stack_pointer_value             = stack_pointer_addr;
            desc.static_base_value               = static_base_addr;
            desc.program_page_address            = program_page_addr;
            desc.blank_check_address             = blank_check_addr;
            desc.erase_sector_address            = erase_sector_addr;
            desc.ram_buffer_save_address         = ram_buffer_addr;
            desc.value_empty                     = val_empty;

            memcpy(&req[pos], &desc, sizeof(desc));
            pos += sizeof(desc);
        }

        memcpy(&req[pos], (const uint8_t *)data + offset, chunk);

        ret = el_async_command_submit(ctx, req.data(), (int)req.size());
        if (ret != RDDI_SUCCESS)
            return ret;

        offset += chunk;
    }

    return RDDI_SUCCESS;
}
