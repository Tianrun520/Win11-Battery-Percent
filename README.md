# Win11 Battery Percent

在 Windows 11 22H2 的任务栏电池图标右侧显示剩余电量，例如 **48%**。数字位于原有电池按钮内，任务栏负责排版、背景和鼠标交互。无需 Windhawk，也没有独立的覆盖窗口。

**实验性项目**。已在 Windows 11 22H2 x64（22621.2215）上验证显示、停用和重新启用。这里只发布源代码。若系统设置已经提供电量百分比开关，建议优先使用系统功能。

## 构建

使用 Visual Studio 2022 或 Build Tools 2022，安装 MSVC v143、Windows 11 SDK 10.0.22621 和 C++ CMake 工具。打开 **x64 Native Tools Command Prompt for VS 2022**，在项目根目录执行以下命令。

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

构建产物为 `build\BatteryPercent.exe` 和 `build\BatteryText.dll`。请将两者放在同一个只有受信任用户能写入的本地目录中。程序会把 DLL 加载到当前桌面的资源管理器进程中，请先审阅代码，避免使用来源不明的二进制文件。

## 使用和停用

在构建目录中执行以下命令，或双击 `BatteryPercent.exe`。

```bat
BatteryPercent.exe
```

在同一目录运行以下命令可移除百分比，恢复电池按钮布局。

```bat
BatteryPercent.exe /stop
```

程序默认不安装服务，也不自动添加登录启动项。需要登录自启时，可在 `shell:startup` 中为程序创建快捷方式，并在目标路径的引号后追加 ` /login`，使程序等待 8 秒后再连接任务栏。资源管理器单独重启后，如数字消失，重新启动程序即可。

若要卸载，删除自己添加的启动快捷方式，执行停用命令，注销再登录后删除程序目录。停用后 DLL 可能仍在资源管理器中保留到该进程退出。

## 实现与限制

- `start.cpp` 通过任务栏窗口识别当前桌面的资源管理器，核对可执行文件路径后使用 [InitializeXamlDiagnosticsEx](https://learn.microsoft.com/windows/win32/api/xamlom/nf-xamlom-initializexamldiagnosticsex) 连接 XAML 诊断接口。
- `text.cpp` 在电池按钮的内容网格中添加不接收鼠标事件的 `TextBlock`，每秒读取一次 [GetSystemPowerStatus](https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-getsystempowerstatus)，只在显示值变化时更新文字。
- 任务栏内部结构可能随 Windows 更新变化。其他 XAML 诊断工具或任务栏扩展也可能发生冲突。若布局异常，请先运行停用命令。若任务栏无响应，保存工作后在任务管理器中重新启动 Windows 资源管理器。
- 运行目录可写时，程序会在 `status.log` 记录控件加载、移除和错误状态。退出码 2 表示未找到任务栏，5 表示缺少 DLL，8 表示连接后未能在等待时间内确认显示。
