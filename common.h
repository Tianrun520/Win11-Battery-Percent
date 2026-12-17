#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <unknwn.h>
#include <ocidl.h>
#include <xamlom.h>
#include <string>
#include <filesystem>
inline constexpr CLSID batteryId = {
    0x9fa89477, 0x63a5, 0x48ed, {0x98, 0x77, 0x36, 0xc3, 0x52, 0x09, 0x4c, 0x24}};
inline DWORD trayProcess()
{
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    DWORD id = 0;
    if (tray)
        GetWindowThreadProcessId(tray, &id);
    return id;
}
inline std::filesystem::path folder(HMODULE module)
{
    wchar_t p[MAX_PATH]{};
    GetModuleFileNameW(module, p, MAX_PATH);
    return std::filesystem::path(p).parent_path();
}
inline const wchar_t *stopFlag = L"Local\\NativeBatteryText_Stop_9fa89477";
inline const wchar_t *activeFlag = L"Local\\NativeBatteryText_Active_9fa89477";
inline constexpr auto launchFlag = L"Local\\BatteryPercent_Launch_9fa89477";
