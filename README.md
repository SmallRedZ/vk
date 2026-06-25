# version.dll 源码还原工程(C++ 忠实还原)

从原始原生 PE(`version.dll`,PE32+ x64,1.68MB)+ RetDec 产物还原。**无加壳**,混淆仅局部明文栈字符串。

## 还原后的架构(= 原始设计)
AheadLib 代理 `version.dll` 侧载 → `DllMain` 起载荷线程 →
- cpp-httplib **HTTP/WebSocket 服务**(WS2_32,独立线程)
- **Detours** 挂 `IDXGISwapChain::Present` → **D3D11 + Dear ImGui** 覆盖层(d3d11/dxgi/D3DCOMPILER_47)
- **NvFBC 屏幕捕获**(`nvfbcwrp.dll`,见 .rsrc)
- **注册表配置**(ADVAPI32,`RegCreateKeyExA`/`RegSetValueExA`)
- **热键/输入**(USER32,`GetAsyncKeyState`/`GetKeyState`)
- 远程命令分发(`cmd.exe`)

## 依赖(原始 PE 的导入)
系统:ADVAPI32 KERNEL32 USER32 GDI32 IMM32 SHELL32 SHLWAPI WS2_32 WININET urlmon IPHLPAPI dwmapi
图形:d3d11 dxgi D3DCOMPILER_47
第三方(**不还原,直接 vendoring 回开源原版**):
- `third_party/cpp-httplib`(单头文件)
- `third_party/imgui`(含 imgui_impl_dx11 + imgui_impl_win32)
- `third_party/Detours`(微软)

## 目录
```
src/proxy/version.def   ✅ 已还原:17 个导出(14→真 version.dll,2→kernel32)
src/dllmain.cpp         ✅ 已还原:入口 + 载荷线程骨架
src/payload/...         ⏳ 待还原:自定义逻辑(见 ../../state/todo.md)
third_party/            ⬜ 待 vendoring 开源库
```

## 构建(目标 Windows / MSVC x64)
1. 部署时把系统 `C:\Windows\System32\version.dll` 复制为同目录 `version_orig.dll`(代理转发目标)。
2. MSVC x64 编译,链接 `src/proxy/version.def`,输出 `version.dll`。
3. 链接库:`ws2_32 d3d11 dxgi d3dcompiler advapi32 shlwapi iphlpapi`(+ Detours)。

> ⚠️ 本机为 Linux 无 MSVC,无法在此编译验证;编译/运行验证需 Windows 主机。
> 还原阶段在此做的是**结构与逻辑核对**(对照 RetDec `.c`/`.dsm` 逐函数),DONE 见 tests/。
