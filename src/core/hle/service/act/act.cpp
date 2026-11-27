// Copyright 2016-2025 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the misc/licenses/gplv2.txt file included.

#include <algorithm>
#include <cstring>
#include <vector>
#include "common/archives.h"
#include "common/logging/log.h"
#include "core/core.h"
#include "core/hle/ipc_helpers.h"
#include "core/hle/kernel/shared_memory.h"
#include "core/hle/service/act/act.h"
#include "core/hle/service/act/act_a.h"
#include "core/hle/service/act/act_errors.h"
#include "core/hle/service/act/act_u.h"

SERIALIZE_EXPORT_IMPL(Service::ACT::Module)
SERVICE_CONSTRUCT_IMPL(Service::ACT::Module)

namespace Service::ACT {

Module::Module(Core::System& system_) : system(system_) {}

Module::Interface::Interface(std::shared_ptr<Module> act, const char* name)
    : ServiceFramework(name, 3), act(std::move(act)) {}

Module::Interface::~Interface() = default;

void Module::Interface::Initialize(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);
    const auto sdk_version = rp.Pop<u32>();
    const auto shared_memory_size = rp.Pop<u32>();
    const auto caller_pid = rp.PopPID();
    [[maybe_unused]] const auto shared_memory = rp.PopObject<Kernel::SharedMemory>();

    LOG_DEBUG(Service_ACT,
              "(STUBBED) called sdk_version={:08X}, shared_memory_size={:08X}, caller_pid={}",
              sdk_version, shared_memory_size, caller_pid);

    IPC::RequestBuilder rb = rp.MakeBuilder(1, 0);
    rb.Push(ResultSuccess);
}

void Module::Interface::GetErrorCode(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);
    const auto result = rp.Pop<Result>();

    LOG_DEBUG(Service_ACT, "called result={:08X}", result.raw);

    const u32 error_code = GetACTErrorCode(result);

    IPC::RequestBuilder rb = rp.MakeBuilder(2, 0);
    rb.Push(ResultSuccess);
    rb.Push(error_code);
}

namespace {
// A single local account with no Nintendo Network ID linked. Without
// console-unique data there is no real account, and leaving these blocks
// unfilled made apps read leftover memory as account details.
constexpr u32 PlaceholderPersistentId = 0x80000001;
constexpr u64 PlaceholderTransferableIdBase = 0x0000000100000001ULL;

std::vector<u8> AccountBlock(u32 block_id) {
    std::vector<u8> out;
    auto put = [&out](const void* data, std::size_t size) {
        const auto* p = static_cast<const u8*>(data);
        out.assign(p, p + size);
    };
    switch (block_id) {
    case 0x1: { const u8 v = 1; put(&v, 1); break; }   // number of accounts
    case 0x2: { const u8 v = 1; put(&v, 1); break; }   // current account slot
    case 0x3: { const u8 v = 1; put(&v, 1); break; }   // default account slot
    case 0x4: { const u64 v = 0; put(&v, 8); break; }  // server time offset
    case 0x5: put(&PlaceholderPersistentId, 4); break; // persistent ID
    case 0x6: put(&PlaceholderTransferableIdBase, 8); break;
    case 0x8: out.assign(0x11, 0); break;              // NNID string: empty (none linked)
    case 0xC: { const u32 v = 0; put(&v, 4); break; }  // principal ID: none
    case 0x12: out.assign(4, 0); break;                // server types
    case 0x1A: { const u8 v = 0; put(&v, 1); break; }  // IsCommitted: no NNID
    default: break;                                    // everything else: zeros
    }
    return out;
}

void WriteBlock(Kernel::MappedBuffer& buffer, u32 size, u32 block_id) {
    const std::size_t len = std::min<std::size_t>(size, buffer.GetSize());
    std::vector<u8> data(len, 0);
    const auto block = AccountBlock(block_id);
    std::memcpy(data.data(), block.data(), std::min(block.size(), len));
    if (len) {
        buffer.Write(data.data(), 0, len);
    }
}
} // namespace

void Module::Interface::GetAccountInfo(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);
    const auto account_slot = rp.Pop<u8>();
    const auto size = rp.Pop<u32>();
    const auto block_id = rp.Pop<u32>();
    auto& output_buffer = rp.PopMappedBuffer();

    WriteBlock(output_buffer, size, block_id);

    LOG_DEBUG(Service_ACT, "(STUBBED) called account_slot={:02X}, size={:08X}, block_id={:08X}",
              account_slot, size, block_id);

    IPC::RequestBuilder rb = rp.MakeBuilder(1, 2);
    rb.Push(ResultSuccess);
    rb.PushMappedBuffer(output_buffer);
}

void Module::Interface::GetCommonInfo(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);
    const auto size = rp.Pop<u32>();
    const auto block_id = rp.Pop<u32>();
    auto& output_buffer = rp.PopMappedBuffer();

    WriteBlock(output_buffer, size, block_id);

    LOG_DEBUG(Service_ACT, "(STUBBED) called size={:08X}, block_id={:08X}", size, block_id);

    IPC::RequestBuilder rb = rp.MakeBuilder(1, 2);
    rb.Push(ResultSuccess);
    rb.PushMappedBuffer(output_buffer);
}

void Module::Interface::GetLastResponseCode(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);
    IPC::RequestBuilder rb = rp.MakeBuilder(2, 0);
    rb.Push(ResultSuccess);
    rb.Push<u32>(0);
    LOG_WARNING(Service_ACT, "(STUBBED) called");
}

void Module::Interface::CancelRequest(Kernel::HLERequestContext& ctx) {
    IPC::RequestParser rp(ctx);
    IPC::RequestBuilder rb = rp.MakeBuilder(1, 0);
    rb.Push(ResultSuccess);
    LOG_WARNING(Service_ACT, "(STUBBED) called");
}

template <class Archive>
void Module::serialize(Archive& ar, const unsigned int) {
    DEBUG_SERIALIZATION_POINT;
}
SERIALIZE_IMPL(Module)

void InstallInterfaces(Core::System& system) {
    auto& service_manager = system.ServiceManager();
    auto act = std::make_shared<Module>(system);
    std::make_shared<ACT_A>(act)->InstallAsService(service_manager);
    std::make_shared<ACT_U>(act)->InstallAsService(service_manager);
}

} // namespace Service::ACT
