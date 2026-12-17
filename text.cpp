#include "common.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Text.h>
#include <thread>
#include <atomic>
#include <fstream>
namespace X = winrt::Windows::UI::Xaml;
namespace C = X::Controls;
using Tree = X::Media::VisualTreeHelper;
static HMODULE module;
static HANDLE stopEvent, activeEvent;
static std::atomic<bool> subscribed = false;
static void report(const wchar_t *msg) noexcept
{
    try
    {
        std::wofstream out(folder(module) / L"status.log", std::ios::app);
        out << msg << L"\n";
    }
    catch (...)
    {
    }
}
static int charge() noexcept
{
    SYSTEM_POWER_STATUS s{};
    return GetSystemPowerStatus(&s) && s.BatteryLifePercent <= 100 ? s.BatteryLifePercent : -1;
}
static void showValue(C::TextBlock label)
{
    auto level = charge();
    auto value = level < 0 ? std::wstring{} : std::to_wstring(level) + L"%";
    if (label.Text() != value)
        label.Text(value);
}
static void removeLabels(C::Grid panel)
{
    auto kids = panel.Children();
    for (uint32_t i = kids.Size(); i > 0; --i)
    {
        auto elem = kids.GetAt(i - 1).try_as<X::FrameworkElement>();
        if (elem && elem.Name() == L"NativeBatteryPercent")
            kids.RemoveAt(i - 1);
    }
}
static void attach(X::FrameworkElement icon)
{
    auto panel = Tree::GetParent(icon).try_as<C::Grid>();
    if (!panel || panel.Name() != L"ContentGrid" || charge() < 0)
    {
        report(L"not a battery grid");
        return;
    }
    for (auto c : panel.Children())
    {
        if (auto item = c.try_as<X::FrameworkElement>();
            item && item.Name() == L"NativeBatteryPercent" &&
            WaitForSingleObject(activeEvent, 0) == WAIT_OBJECT_0)
            return;
    }
    removeLabels(panel);
    auto parent = Tree::GetParent(panel);
    if (!parent)
        return;
    auto host = Tree::GetParent(parent).try_as<X::FrameworkElement>();
    if (!host || host.Name() != L"SystemTrayIcon")
    {
        report(L"unexpected host");
        return;
    }
    auto margin = icon.Margin();
    C::TextBlock label;
    label.Name(L"NativeBatteryPercent");
    label.IsHitTestVisible(false);
    label.FontSize(12);
    label.VerticalAlignment(X::VerticalAlignment::Center);
    label.HorizontalAlignment(X::HorizontalAlignment::Left);

    label.Margin({24, 0, 0, 0});
    showValue(label);
    auto prev = icon.HorizontalAlignment();
    X::DispatcherTimer ticker;
    ticker.Interval(std::chrono::seconds(1));
    ticker.Tick([text = label, image = icon, panel, prev, margin](auto const &sender,
                                                                  auto const &) noexcept {
        try
        {
            if (WaitForSingleObject(stopEvent, 0) == WAIT_OBJECT_0 || !image.IsLoaded())
            {
                auto timer = sender.template as<X::DispatcherTimer>();
                timer.Stop();
                removeLabels(panel);
                image.HorizontalAlignment(prev);
                image.Margin(margin);
                ResetEvent(activeEvent);
                report(L"removed");
                return;
            }
            showValue(text);
        }
        catch (...)
        {
            ResetEvent(activeEvent);
        }
    });
    panel.Children().Append(label);
    try
    {
        icon.HorizontalAlignment(X::HorizontalAlignment::Left);
        auto m = margin;
        m.Right += 24;
        icon.Margin(m);
        ticker.Start();
        SetEvent(activeEvent);
        report(L"added");
    }
    catch (...)
    {
        uint32_t i;
        if (panel.Children().IndexOf(label, i))
            panel.Children().RemoveAt(i);
        icon.HorizontalAlignment(prev);
        icon.Margin(margin);
    }
}
struct Observer
    : winrt::implements<Observer, IVisualTreeServiceCallback2, IVisualTreeServiceCallback>
{
    winrt::com_ptr<IXamlDiagnostics> diag;
    explicit Observer(winrt::com_ptr<IXamlDiagnostics> d) : diag(d)
    {
    }
    HRESULT STDMETHODCALLTYPE OnElementStateChanged(InstanceHandle, VisualElementState,
                                                    LPCWSTR) noexcept override
    {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnVisualTreeChange(ParentChildRelation, VisualElement node,
                                                 VisualMutationType change) noexcept override
    {
        try
        {
            if (change != Add || !node.Type || WaitForSingleObject(stopEvent, 0) == WAIT_OBJECT_0)
                return S_OK;
            std::wstring_view type(node.Type);
            if (type != L"SystemTray.TextIconContent" && type != L"SystemTray.BatteryIconContent")
                return S_OK;
            winrt::Windows::Foundation::IInspectable item{nullptr};
            winrt::check_hresult(diag->GetIInspectableFromHandle(
                node.Handle, reinterpret_cast<::IInspectable **>(winrt::put_abi(item))));
            auto icon = item.try_as<X::FrameworkElement>();
            if (!icon)
                return S_OK;

            icon.Dispatcher().RunAsync(
                winrt::Windows::UI::Core::CoreDispatcherPriority::Normal, [icon]() noexcept {
                    try
                    {
                        auto name = winrt::get_class_name(icon);
                        if (name == L"SystemTray.BatteryIconContent")
                        {
                            report(L"battery");
                            attach(icon);
                            return;
                        }
                        auto grid = Tree::GetParent(icon).try_as<C::Grid>();
                        if (!grid || grid.Name() != L"ContentGrid")
                            return;
                        auto find = [](auto &self, X::DependencyObject obj, int depth) -> bool {
                            if (depth > 6)
                                return false;
                            if (auto t = obj.try_as<C::TextBlock>())
                            {
                                auto s = t.Text();
                                return !s.empty() && ((s[0] >= 0xEBA0 && s[0] <= 0xEBC0) ||
                                                      (s[0] >= 0xE850 && s[0] <= 0xE863));
                            }
                            for (int i = 0; i < Tree::GetChildrenCount(obj); i++)
                                if (self(self, Tree::GetChild(obj, i), depth + 1))
                                    return true;
                            return false;
                        };
                        if (find(find, icon, 0))
                        {
                            attach(icon);
                        }
                    }
                    catch (...)
                    {
                        report(L"layout error");
                    }
                });
        }
        catch (...)
        {
            report(L"element error");
        }
        return S_OK;
    }
};
struct Site : winrt::implements<Site, IObjectWithSite>
{
    winrt::com_ptr<IUnknown> site;
    HRESULT STDMETHODCALLTYPE SetSite(IUnknown *value) noexcept override
    {
        try
        {
            site.copy_from(value);
            if (!value || trayProcess() != GetCurrentProcessId())
                return S_OK;
            auto tree = site.as<IVisualTreeService>();
            auto diag = site.as<IXamlDiagnostics>();
            if (subscribed.exchange(true))
                return S_OK;
            if (!stopEvent)
                stopEvent = CreateEventW(nullptr, TRUE, FALSE, stopFlag);
            if (!activeEvent)
                activeEvent = CreateEventW(nullptr, TRUE, FALSE, activeFlag);
            if (!stopEvent || !activeEvent)
                return E_FAIL;
            ResetEvent(stopEvent);

            std::thread([tree, diag] {
                try
                {
                    winrt::init_apartment();
                    auto observer = winrt::make_self<Observer>(diag);
                    winrt::check_hresult(tree->AdviseVisualTreeChange(
                        static_cast<IVisualTreeServiceCallback2 *>(observer.get())));

                    if (WaitForSingleObject(activeEvent, 15000) != WAIT_OBJECT_0)
                        SetEvent(stopEvent);
                    else
                        WaitForSingleObject(stopEvent, INFINITE);
                    tree->UnadviseVisualTreeChange(
                        static_cast<IVisualTreeServiceCallback2 *>(observer.get()));
                }
                catch (...)
                {
                    report(L"diagnostics error");
                }
                subscribed = false;
            }).detach();
            return S_OK;
        }
        catch (...)
        {
            return winrt::to_hresult();
        }
    }
    HRESULT STDMETHODCALLTYPE GetSite(REFIID id, void **result) noexcept override
    {
        return site ? site->QueryInterface(id, result) : E_FAIL;
    }
};
struct Factory : winrt::implements<Factory, IClassFactory>
{
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID riid,
                                             void **result) noexcept override
    {
        if (outer)
            return CLASS_E_NOAGGREGATION;
        try
        {
            return winrt::make_self<Site>()->QueryInterface(riid, result);
        }
        catch (...)
        {
            return winrt::to_hresult();
        }
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) noexcept override
    {
        return S_OK;
    }
};
STDAPI DllGetClassObject(REFCLSID id, REFIID riid, void **result)
{
    if (id != batteryId || trayProcess() != GetCurrentProcessId())
        return CLASS_E_CLASSNOTAVAILABLE;
    try
    {
        return winrt::make_self<Factory>()->QueryInterface(riid, result);
    }
    catch (...)
    {
        return winrt::to_hresult();
    }
}
STDAPI DllCanUnloadNow()
{
    return S_FALSE;
}
BOOL WINAPI DllMain(HMODULE h, DWORD reason, void *)
{
    if (reason == DLL_PROCESS_ATTACH)
        module = h;
    return TRUE;
}
