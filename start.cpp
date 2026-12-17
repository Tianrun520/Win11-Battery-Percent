#include "common.h"
#include <shellapi.h>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR param, int)
{
    if (!wcscmp(param, L"/stop"))
    {
        HANDLE stop = OpenEventW(EVENT_MODIFY_STATE, FALSE, stopFlag);
        if (stop)
        {
            SetEvent(stop);
            CloseHandle(stop);
            Sleep(1500);
        }
        return 0;
    }
    if (auto h = OpenEventW(SYNCHRONIZE, FALSE, activeFlag))
    {
        bool running = WaitForSingleObject(h, 0) == WAIT_OBJECT_0;
        CloseHandle(h);
        if (running)
            return 0;
    }
    if (!wcscmp(param, L"/login"))
        Sleep(8000);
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
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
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
        Sleep(100);
    }
    return 8;
}
