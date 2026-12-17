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

## 启动与管理

进入构建目录，双击 `BatteryPercent.exe` 可显示电量。启动器完成操作后退出，不需要常驻的独立后台程序。

| 命令 | 作用 |
| --- | --- |
| `BatteryPercent.exe /settings` | 查看当前会话、启动快捷方式和 DLL 状态，打开系统启动设置或启动文件夹 |
| `BatteryPercent.exe /status` | 只查询显示状态。退出码 0 表示已显示，1 表示未显示 |
| `BatteryPercent.exe /stop` | 取消等待中的启动或停止本次显示，保留下次登录的设置 |
| `BatteryPercent.exe /login` | 登录模式，等待任务栏通知区就绪。每半秒检查一次，连续确认四次，最多等待 30 秒 |

### 登录自启

程序使用当前用户的交互式桌面。Windows 服务运行在隔离的会话中，无法直接管理用户桌面上的任务栏。项目不注册系统服务，也不修改全局启动策略。参见[微软的交互式服务说明](https://learn.microsoft.com/windows/win32/services/interactive-services)。

启动项由用户管理。已有启动快捷方式的用户可以继续使用原来的 `/login` 参数，无需重复添加。在管理窗口中点击「启动设置」，可在 Windows 中检查或更改开关。窗口只识别当前用户启动文件夹中指向本程序的快捷方式，有快捷方式不代表系统已允许它运行。若有多个重复项，可通过「启动文件夹」检查。

同一会话只允许一个启动过程。任务栏未就绪时程序会超时退出，不会无限重试。若资源管理器单独重启后数字消失，可手动重新运行程序。

### 停用与卸载

只想临时停用时点击「停止本次显示」。若要彻底卸载，在启动文件夹中移除本程序的快捷方式，执行停用命令，再注销并重新登录。此时可删除程序目录和自行添加的开始菜单快捷方式。停用后 DLL 可能仍在资源管理器中保留到该进程退出。

其他退出码包括 9（不支持的参数）、10（无法创建会话启动标记）、11（停止请求失败）、12（停止超时）、13（COM 初始化失败）、14（无法创建设置窗口）和 15（启动已取消）。

## 实现与限制

- `start.cpp` 通过任务栏窗口识别当前桌面的资源管理器，核对可执行文件路径后使用 [InitializeXamlDiagnosticsEx](https://learn.microsoft.com/windows/win32/api/xamlom/nf-xamlom-initializexamldiagnosticsex) 连接 XAML 诊断接口。
- `text.cpp` 在电池按钮的内容网格中添加不接收鼠标事件的 `TextBlock`，每秒读取一次 [GetSystemPowerStatus](https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-getsystempowerstatus)，只在显示值变化时更新文字。
- 任务栏内部结构可能随 Windows 更新变化。其他 XAML 诊断工具或任务栏扩展也可能发生冲突。若布局异常，请先运行停用命令。若任务栏无响应，保存工作后在任务管理器中重新启动 Windows 资源管理器。
- 运行目录可写时，程序会在 `status.log` 记录控件加载、移除和错误状态。退出码 2 表示未找到任务栏，5 表示缺少 DLL，8 表示连接后未能在等待时间内确认显示。
