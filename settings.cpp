#include "common.h"
#include <shlobj.h>
#include <shellapi.h>
#include <wrl/client.h>

bool isActive()
{
    HANDLE event = OpenEventW(SYNCHRONIZE, FALSE, activeFlag);
    if (!event)
        return false;
    bool active = WaitForSingleObject(event, 0) == WAIT_OBJECT_0;
    CloseHandle(event);
    return active;
}

static bool pending()
{
    HANDLE event = OpenEventW(SYNCHRONIZE, FALSE, launchFlag);
    if (!event)
        return false;
    CloseHandle(event);
    return true;
}

int requestStop()
{
    if (auto launch = OpenEventW(EVENT_MODIFY_STATE, FALSE, launchFlag))
    {
        SetEvent(launch);
        CloseHandle(launch);
    }
    HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, stopFlag);
    if (!event)
        return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : 11;
    bool sent = SetEvent(event);
    CloseHandle(event);
    if (!sent)
        return 11;
    for (int i = 0; i < 40 && isActive(); ++i)
        Sleep(100);
    return isActive() ? 12 : 0;
}

static std::wstring startupFolder()
{
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Startup, 0, nullptr, &path)))
        return {};
    std::wstring name(path);
    CoTaskMemFree(path);
    return name;
}

// Read only. Windows remains responsible for the enabled/disabled switch.
static std::wstring shortcutStatus()
{
    namespace fs = std::filesystem;
    const auto dir = startupFolder();
    if (dir.empty())
        return L"无法读取启动文件夹";
    int matches = 0;
    bool login = false;
    std::wstring name;
    const auto expected = folder(nullptr) / L"BatteryPercent.exe";
    std::error_code ec;
    for (const auto &entry : fs::directory_iterator(dir, ec))
    {
        if (_wcsicmp(entry.path().extension().c_str(), L".lnk"))
            continue;
        Microsoft::WRL::ComPtr<IShellLinkW> link;
        Microsoft::WRL::ComPtr<IPersistFile> file;
        if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&link))) ||
            FAILED(link.As(&file)) || FAILED(file->Load(entry.path().c_str(), STGM_READ)))
            continue;
        wchar_t path[MAX_PATH]{}, args[MAX_PATH]{};
        if (link->GetPath(path, MAX_PATH, nullptr, SLGP_RAWPATH) != S_OK ||
            _wcsicmp(path, expected.c_str()))
            continue;
        link->GetArguments(args, MAX_PATH);
        if (args[0] && _wcsicmp(args, L"/login"))
            continue;
        ++matches;
        name = entry.path().stem().wstring();
        login = args[0] != 0;
    }
    if (ec)
        return L"无法读取启动文件夹";
    if (matches > 1)
        return L"发现多个启动项，请检查启动文件夹";
    if (!matches)
        return L"未找到指向本程序的启动快捷方式";
    return name + (login ? L"（登录模式）" : L"（普通模式）");
}

static void refresh(HWND window)
{
    bool active = isActive();
    SetDlgItemTextW(window, 201,
                    active      ? L"正在显示电量"
                    : pending() ? L"等待任务栏就绪"
                                : L"未显示电量");
    EnableWindow(GetDlgItem(window, 303), active || pending());
    SetDlgItemTextW(window, 202, shortcutStatus().c_str());
    SetDlgItemTextW(window, 203,
                    std::filesystem::is_regular_file(folder(nullptr) / L"BatteryText.dll")
                        ? L"已找到 BatteryText.dll"
                        : L"缺少 BatteryText.dll");
}

static INT_PTR CALLBACK dialog(HWND window, UINT msg, WPARAM wp, LPARAM)
{
    try
    {
        if (msg == WM_INITDIALOG || (msg == WM_ACTIVATE && LOWORD(wp) != WA_INACTIVE))
        {
            refresh(window);
            return TRUE;
        }
        if (msg != WM_COMMAND)
            return FALSE;
        switch (LOWORD(wp))
        {
        case IDOK:
        case IDCANCEL:
            EndDialog(window, 0);
            return TRUE;
        case 301:
        case 302: {
            std::wstring target = LOWORD(wp) == 301 ? L"ms-settings:startupapps" : startupFolder();
            if (target.empty() || (INT_PTR)ShellExecuteW(window, L"open", target.c_str(), nullptr,
                                                         nullptr, SW_SHOWNORMAL) <= 32)
                MessageBoxW(window, L"无法打开 Windows 设置或启动文件夹。", L"任务栏电量百分比",
                            MB_ICONWARNING);
            return TRUE;
        }
        case 303:
            if (requestStop())
                MessageBoxW(window, L"尚未确认停止，请稍后再试。", L"任务栏电量百分比",
                            MB_ICONWARNING);
            refresh(window);
            return TRUE;
        }
    }
    catch (...)
    {
        SetDlgItemTextW(window, 202, L"读取状态失败");
    }
    return FALSE;
}

int showSettings(HINSTANCE instance)
{
    auto hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr))
        return 13;
    auto rc = DialogBoxParamW(instance, MAKEINTRESOURCEW(101), nullptr, dialog, 0);
    CoUninitialize();
    return rc == -1 ? 14 : 0;
}
