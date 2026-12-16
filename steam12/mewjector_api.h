#pragma once

#include <cstdint>
#include <windows.h>

struct MewjectorApi {
    using GetVersionFn = int (*)();
    using GetGameBaseFn = std::uintptr_t (*)();
    using LogFn = void (*)(const char* owner, const char* message);
    using InstallHookFn = bool (*)(std::uint32_t rva, int stolen_bytes_or_zero,
                                   void* hook, void** original_out,
                                   int priority, const char* owner);
    using RegisterNameFn = bool (*)(const char* name, void* value);
    using LookupNameFn = void* (*)(const char* name);

    GetVersionFn get_version = nullptr;
    GetGameBaseFn get_game_base = nullptr;
    LogFn log = nullptr;
    InstallHookFn install_hook = nullptr;
    RegisterNameFn register_name = nullptr;
    LookupNameFn lookup_name = nullptr;

    bool ok() const {
        return get_version && get_game_base && log && install_hook;
    }
};

inline MewjectorApi LoadMewjectorApi() {
    MewjectorApi api;
    HMODULE mewjector = GetModuleHandleA("version.dll");
    if (!mewjector) {
        return api;
    }

    api.get_version = reinterpret_cast<MewjectorApi::GetVersionFn>(
        GetProcAddress(mewjector, "MJ_GetVersion"));
    api.get_game_base = reinterpret_cast<MewjectorApi::GetGameBaseFn>(
        GetProcAddress(mewjector, "MJ_GetGameBase"));
    api.log = reinterpret_cast<MewjectorApi::LogFn>(
        GetProcAddress(mewjector, "MJ_Log"));
    api.install_hook = reinterpret_cast<MewjectorApi::InstallHookFn>(
        GetProcAddress(mewjector, "MJ_InstallHook"));
    api.register_name = reinterpret_cast<MewjectorApi::RegisterNameFn>(
        GetProcAddress(mewjector, "MJ_RegisterName"));
    api.lookup_name = reinterpret_cast<MewjectorApi::LookupNameFn>(
        GetProcAddress(mewjector, "MJ_LookupName"));

    return api;
}
