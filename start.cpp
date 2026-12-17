#include "common.h"
#include <memory>
#include <string_view>

bool isActive();
int requestStop();
int showSettings(HINSTANCE);

static bool trayReady()
{
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    return tray && FindWindowExW(tray, nullptr, L"TrayNotifyWnd", nullptr);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR param, int)
{
    const std::wstring_view option(param);
    if (option == L"/settings")
        return showSettings(instance);
    if (option == L"/status")
        return isActive() ? 0 : 1;
    if (option == L"/stop")
        return requestStop();
    if (!option.empty() && option != L"/login")
        return 9;
    if (isActive())
        return 0;
    // One launch at a time per interactive session. Never run a background service.
    HANDLE lock = CreateEventW(nullptr, TRUE, FALSE, launchFlag);
    DWORD error = GetLastError();
    if (!lock)
        return 10;
    std::unique_ptr<void, decltype(&CloseHandle)> guard(lock, CloseHandle);
    if (error == ERROR_ALREADY_EXISTS)
        return 0;
    if (option == L"/login")
    {
        // Require a stable notification area before starting, with a bounded wait.
        int ready = 0;
        for (int i = 0; i < 60 && ready < 4; ++i)
        {
            if (WaitForSingleObject(lock, 500) != WAIT_TIMEOUT)
                return 15;
            ready = trayReady() ? ready + 1 : 0;
        }
        if (ready < 4)
            return 2;
    }
    if (isActive())
        return 0;
    if (WaitForSingleObject(lock, 0) != WAIT_TIMEOUT)
        return 15;
    DWORD pid = trayProcess();
    if (!pid)
        return 2;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc)
        return 3;
    wchar_t file[MAX_PATH]{}, windows[MAX_PATH]{};
    DWORD n = MAX_PATH;
    GetWindowsDirectoryW(windows, MAX_PATH);
    bool shell = QueryFullProcessImageNameW(proc, 0, file, &n) &&
                 !_wcsicmp(file, (std::wstring(windows) + L"\\explorer.exe").c_str());
    CloseHandle(proc);
    if (!shell || pid != trayProcess())
        return 4;
    auto plugin = folder(nullptr) / L"BatteryText.dll";
    if (!std::filesystem::is_regular_file(plugin))
        return 5;
    auto xaml = LoadLibraryExW(L"Windows.UI.Xaml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!xaml)
        return 6;
    auto connect = reinterpret_cast<decltype(&InitializeXamlDiagnosticsEx)>(
        GetProcAddress(xaml, "InitializeXamlDiagnosticsEx"));
    if (!connect)
        return 7;
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 13;
    HRESULT result = E_FAIL;
    for (int i = 1; i <= 8 && pid == trayProcess(); i++)
    {
        auto endpoint = L"VisualDiagConnection" + std::to_wstring(i);
        result = connect(endpoint.c_str(), pid, L"", plugin.c_str(), batteryId, nullptr);
        if (result != HRESULT_FROM_WIN32(ERROR_NOT_FOUND))
            break;
    }
    CoUninitialize();
    if (FAILED(result))
        return result;
    for (int i = 0; i < 60; i++)
    {
        if (auto h = OpenEventW(SYNCHRONIZE, FALSE, activeFlag))
        {
            bool ok = WaitForSingleObject(h, 0) == WAIT_OBJECT_0;
            CloseHandle(h);
            if (ok)
                return 0;
        }
        if (WaitForSingleObject(lock, 100) != WAIT_TIMEOUT)
        {
            requestStop();
            return 15;
        }
    }
    return 8;
}
