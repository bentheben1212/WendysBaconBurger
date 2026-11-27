// Copyright 2015 Citra Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#include <array>
#include <cstring>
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
    const u32 buffer_address = rp.Pop<u32>(); // caller's address of the buffer below
    const u32 buffer_size = rp.Pop<u32>();
    auto& buffer = rp.PopMappedBuffer();

    // The eShop (tiger) reads reply word [2] as a pointer to an account-info
    // struct that NIM builds inside this buffer. From the eShop's checks:
    //   +0x00 char*  numeric string (parsed and stored)
    //   +0x04 char*  account status, must start with 'R' or 'T'
    //   +0x14 char*  8 bytes copied by the caller
    //   +0x24 u32    service standby (maintenance) flag, must be 0
    // Other fields are left zero.
    std::array<u8, 0x60> block{};
    auto put32 = [&](std::size_t off, u32 v) { std::memcpy(block.data() + off, &v, 4); };
    constexpr std::size_t str_number = 0x40, str_status = 0x44, str_code = 0x48;
    put32(0x00, buffer_address + str_number);
    put32(0x04, buffer_address + str_status);
    put32(0x14, buffer_address + str_code);
    put32(0x24, 0);
    std::memcpy(block.data() + str_number, "0", 2);
    std::memcpy(block.data() + str_status, "R", 2);
    std::memcpy(block.data() + str_code, "US", 3);
    if (buffer.GetSize() >= block.size()) {
        buffer.Write(block.data(), 0, block.size());
    }

    IPC::RequestBuilder rb = rp.MakeBuilder(2, 2);
    rb.Push(ResultSuccess);
    rb.Push<u32>(buffer_address);
    rb.PushMappedBuffer(buffer);

    LOG_WARNING(Service_NIM, "(STUBBED) called, buffer=0x{:08X}, buffer_size=0x{:X}",
                buffer_address, buffer_size);
}

} // namespace Service::NIM
