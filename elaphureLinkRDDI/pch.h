#ifndef PCH_H
#define PCH_H

#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS 1
#endif

#include "framework.h"

#include "rddi_dap.h"
#include "rddi_dap_cmsis.h"
#include "rddi_dap_jtag.h"
#include "rddi_dap_swo.h"

#include "../common/ipc_common.hpp"
#include "../common/dap.hpp"
#include "../common/el_command.h"

#define EL_SHOW_WARNING_MSG_BOX(msg, title) MessageBox(NULL, const_cast<LPCSTR>(msg), const_cast<LPCSTR>(title), MB_ICONWARNING | MB_SYSTEMMODAL)

#endif //PCH_H
