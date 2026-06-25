# version.dll Payload —— 还原源码说明 (README)

本目录是对 **AheadLib 代理 `version.dll`(Windows x64)** 中"自定义业务逻辑"
部分的源码级还原。还原来自 RetDec 反编译产物,遵循一条铁律:

> **第三方 / CRT / STL / 公共库一律不重写**,只识别、声明并标注原始地址,
> 留待 vendoring(Detours / Dear ImGui / cpp-httplib)与 MSVC CRT 提供实现。

每个还原函数都带 `// orig: function_<hex> @<addr>` 注释,可回溯到二进制地址。
不确定处统一以 `// UNSURE:` / `// TODO` 标记。

---

## 1. 目录结构

| 文件 | 子系统 | 内容概要 |
|---|---|---|
| `common.h` | (共享) | 公共 include、RetDec→真实符号映射、跨 TU 类型、第三方库声明 |
| `init_strings.cpp` | init_strings | 模块加载期静态初始化:特工名表(30)、武器名表(21)、VK 键名表(127) |
| `hook_engine.cpp` | hook_engine | win32u!NtGdiDdDDISubmitCommand 一次性自卸载 inline hook(基于 Detours) |
| `overlay_d3d_imgui.cpp` | overlay_d3d_imgui | D3D11 叠加窗口 + Dear ImGui;DPI、热键、共享内存 IPC、GPU 探测、渲染循环 |
| `http_server.cpp` | http_server | cpp-httplib 服务端:`/login` `/query` `/unbind` 路由 + cmd.exe 拉起浏览器 |
| `http_client.cpp` | http_client | 原始 TCP 定长帧客户端(connect/send/recv/重连)+ 网卡 MAC HWID |
| `command_dispatch.cpp` | command_dispatch | 进程/外壳执行:wmic 主板序列号、ShellExecuteW open、文件清理 + 拉起浏览器 |
| `COVERAGE.md` | —— | 覆盖率报告:已还原函数表、未覆盖缺口、整体覆盖率 |

### 子系统行为速览

- **init_strings**:这是一个 Valorant CN 外挂/叠加层的名称本地化表。`g925` 特工表、
  `g928` 武器表、VK→键名 map 均在模块加载时由 CRT 静态初始化器(`atexit` 注册)填充。
- **hook_engine**:对图形提交路径 `NtGdiDdDDISubmitCommand` 下 detour,首次进入即自卸载,
  用 `g898/g899` 哨兵记录原始调用指针(消费方在另一子系统)。
- **overlay_d3d_imgui**:注册 `DesktopLyricClassW`(标题 `DesktopLyric`)的分层、点击穿透、
  排除截图(`WDA_EXCLUDEFROMCAPTURE`)置顶窗口;HOME 切换可见、从 `%WINDIR%\Fonts`
  载入 CJK 字体(msyh.ttf/simsun.ttc);通过命名共享内存 `"G"` 与其余子系统通信。
- **http_server / command_dispatch**:本地 `127.0.0.1:2904` HTTP 服务 + 卡密(license)接口;
  启动时删除投放的代理桩 `7winmm.dll`、用 `cmd.exe /c start` 打开本地 UI。
- **http_client**:与 C2/授权后端的私有二进制协议(带 magic + XOR 混淆 + 会话密钥派生),
  外加网卡 MAC / 主板序列号 HWID 采集。

---

## 2. 当前状态

- 已写出函数体的 `// orig:` 锚点:**36 个**(其中约 22 个为真正自定义业务逻辑,
  14 个为 vendored/library 仅声明映射)。
- 命中 219 个内联字符串主目标:**15 个**;按字符串体量加权覆盖率 **≈ 54%**。
- 详见 `COVERAGE.md`。

> 注意:`command_dispatch.cpp` 已落地于磁盘但未在原始清单 JSON 中列出;其
> `launch_local_ui_and_cleanup`(0x18007d6d0)与 `http_server.cpp` 的
> `payload_http_server_main` 同址不同切片,assembly 阶段需合并去重。

---

## 3. 下一步 (Next Steps)

### 3.1 Vendoring 第三方库

把以下开源库以源码形式纳入,并把 .cpp 里声明的桩绑定到上游实现:

| 库 | 绑定的锚点 | 备注 |
|---|---|---|
| **Microsoft Detours** | `DetourTransactionBegin/UpdateThread/Attach/Detach/Commit`(1800dce20…) | 用 upstream 标准 API,签名已对齐 |
| **Dear ImGui**(+ Win32/DX11 后端) | `ImGui_Impl*`(18000e4b0/e8f0/ea50/ec20/f3f0/fcd0) | 含嵌入的 vs_4_0/ps_4_0 shader,可作 vendoring 校验 |
| **cpp-httplib** | `httplib::Post/set_content/get_param_value`(18006c410/693c0/69560) | 服务端 + 客户端;listen 走库内部 |

### 3.2 补全 TODO 函数(按优先级)

1. **function_18007bd90(60 串,最大缺口)** —— config_reg / config_file / **net_http_dl**。
   字符串密度最高的未覆盖函数,疑似配置(注册表+文件)读写与 HTTP 下载/自更新。
   补全它对理解配置加载与远端更新链路价值最高。
2. **function_1800f7790(26 串)** —— 大量内联文本构造(路径/格式化),需先定位子系统归属。
3. **function_1800723b0(19 串)** —— server_net 邻近,疑似请求/响应文本构造。
4. http_server 的 **g244 默认 catch-all 路由处理体**(目前 TODO/nullptr)。
5. init_strings 的 **VK F2..F24 / OEM 键名**(经 function_180009c80/c90/ca0 XOR thunk,
   需从访问器实际解码而非立即数)。
6. http_client 的 **recvFrame 分发尾**(magic 0x6a5d85c495e6fbc3 / 0x1c5be9ec23df917)与
   反篡改 ratchet(g513/g514/g515/g516)—— 归属协议/反调试子系统。

剩余 ~204 个内联字符串函数清单见 `COVERAGE.md` 第 2 节。

### 3.3 Windows / MSVC 编译

- 工具链:**MSVC (x64)**,目标 Windows;C++17。
- 依赖 SDK:`d3d11` `dxgi` `dwmapi` `shlobj` `shlwapi` `iphlpapi` `ws2_32` `user32` `shcore`。
- 步骤建议:
  1. 把 `common.h` 接入各 .cpp(把重复的 include / 库声明 / 类型逐个替换为 `#include "common.h"`)。
  2. vendoring 上述三库,补 include 路径与 lib。
  3. 先以"业务 TU + 库桩"链接出一个能编译的 skeleton;未还原的 TODO 函数先留空桩。
  4. 逐个补全 3.2 的 TODO,使用 `// orig:` 地址回查 RetDec / 二进制核对。
- 注意点:
  - 多处 partial-fidelity 函数保留了反编译器的可疑位运算(如 sendFrame off-by-one),
    上 Windows 实测前不要"修正",以免偏离原始行为。
  - 全局变量(g512/g561/g897…)需在 assembly 阶段统一定义一次。
  - `securityCookieEpilogue` 在真实编译中应替换为编译器自带的 `/GS` 栈 cookie 机制。
