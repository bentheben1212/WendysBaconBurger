// Copyright 2015 Citra Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#include "common/archives.h"
#include "common/logging/log.h"
#include "core/hle/ipc_helpers.h"
#include "core/hle/service/nim/nim_s.h"

SERIALIZE_EXPORT_IMPL(Service::NIM::NIM_S)

namespace Service::NIM {

NIM_S::NIM_S() : ServiceFramework("nim:s", 1) {
    const FunctionInfo functions[] = {
        // clang-format off
        {0x000A, &NIM_S::CheckSysupdateAvailableSOAP, "CheckSysupdateAvailableSOAP"},
        {0x0016, nullptr, "ListTitles"},
        {0x0029, nullptr, "AccountCheckBalanceSOAP"},
        {0x002D, nullptr, "DownloadTickets"},
        {0x0042, nullptr, "StartDownload"},
        {0x0057, &NIM_S::ConnectNoTicketDownload, "ConnectNoTicketDownload"},
        // clang-format on
    };
    RegisterHandlers(functions);
}

NIM_S::~NIM_S() = default;

void NIM_S::CheckSysupdateAvailableSOAP(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);

    // Always report that no system update is available. Without this, the
    // unimplemented-function fallback returned success with no value and the
    // eShop read leftover memory as "update available".
    IPC::RequestBuilder rb = rp.MakeBuilder(2, 0);
    rb.Push(ResultSuccess);
    rb.Push<u8>(0); // update available: false

    LOG_WARNING(Service_NIM, "(STUBBED) called, reporting no update available");
}

void NIM_S::ConnectNoTicketDownload(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);
    const u32 unknown = rp.Pop<u32>();
    const u32 buffer_size = rp.Pop<u32>();
    auto& buffer = rp.PopMappedBuffer();

    // Hand the caller's buffer back so the reply is a well-formed IPC response.
    // The generic unimplemented fallback left the request words in place, and
    // the eShop then treated the buffer size (0x20000) as a pointer.
    IPC::RequestBuilder rb = rp.MakeBuilder(1, 2);
    rb.Push(ResultSuccess);
    rb.PushMappedBuffer(buffer);

    LOG_WARNING(Service_NIM, "(STUBBED) called, unknown=0x{:08X}, buffer_size=0x{:X}", unknown,
                buffer_size);
}

} // namespace Service::NIM
