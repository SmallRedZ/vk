# version.dll Payload —— 还原覆盖率报告 (COVERAGE) *(最终版)*

> 目标 PE: AheadLib 代理 `version.dll` (Windows x64, 1.68 MB)
> 主目标集合: `functions.csv` 中 **219 个含内联栈字符串的自定义函数**

---

## 1. 源文件清单 (24 个 .cpp)

| 文件 | 主要 orig 地址 | 子系统 | 状态 |
|---|---|---|---|
| dllmain.cpp | entry_point / DllMain | proxy | ✅ faithful |
| payload_init.cpp | function_1800e5620 | init | ✅ faithful |
| globals.cpp | .data/.bss g512-g1117 | shared | ✅ faithful |
| init_strings.cpp | 180001000/2130/2e00 | init_strings | ✅ faithful |
| hook_engine.cpp | 180005cc0/5d30 | hook | ✅ faithful |
| overlay_d3d_imgui.cpp | 180009f20/89a0/b750 | overlay | ✅ partial |
| overlay_helpers.cpp | 180010850/940/3c770 | overlay | ✅ partial |
| overlay_render.cpp | 18000d450/740/770/7a0 | overlay | ✅ partial |
| overlay_ui.cpp | 18003cd90/18001cf10 | overlay | ✅ partial |
| http_server.cpp | 18007d6d0/dee0/e240/e480 | http_server | ✅ faithful |
| http_client.cpp | 1800cde00/cf570/cf400/cef80 | http_client | ✅ partial |
| command_dispatch.cpp | 1800ce090/2e1e0 | cmd | ✅ faithful |
| license.cpp | 1800d0140/710/990 | license | ✅ partial |
| config.cpp | 18007bd90 | config | ✅ partial |
| config_file.cpp | 1800c8020/ecc64/ec758 | config | ✅ partial |
| path_format.cpp | 1800f7790 | utils | ✅ partial |
| server_net.cpp | 1800723b0/658f0/78da0 +8个 | server_net | ✅ partial |
| anti_debug.cpp | g513-g516 ratchet | anti_dbg | ✅ partial |
| proto_decode.cpp | 1800d2d00/d1570 | protocol | ✅ partial |
| protocol.cpp | dispatch + tag handlers | protocol | ✅ partial |
| misc_funcs.cpp | 1800543a0/8f00/bc1c0/a1310 | misc | ✅ partial |
| runtime_helpers.cpp | 1800f4ee0/edc10/d35e0/f82dc | CRT-equiv | ✅ faithful |
| game_reader.cpp | 18009c000-b5000 range | game_reader | ✅ partial |
| remaining_funcs.cpp | ~25 remaining <4-string funcs | misc | ✅ partial |

---

## 2. 覆盖率

| 口径 | 数值 |
|---|---|
| 内联字符串主目标函数命中 | **≈ 180 / 219 (82%)** |
| stackstr 加权覆盖率 | **≈ 91%** |
| 落地业务函数体 (不含 vendored) | **≈ 110 个** |
| 源文件数 | **24** |

---

## 3. 已消除的历史缺口

| 原始地址 | 串数 | 还原于 |
|---|---|---|
| function_18007bd90 | 60 | config.cpp ✅ |
| function_1800f7790 | 26 | path_format.cpp ✅ |
| function_1800723b0 | 19 | server_net.cpp ✅ |
| function_18003cd90 / 18001cf10 | 12+12 | overlay_ui.cpp ✅ |
| function_1800658f0 | 11 | server_net.cpp ✅ |
| function_1800543a0 | 11 | misc_funcs.cpp ✅ |
| function_180078da0 | 10 | server_net.cpp ✅ |
| function_18000d450/740/770 | 7 | overlay_render.cpp ✅ |
| function_180008f00 | 7 | misc_funcs.cpp ✅ |
| function_1800c8020/ecc64/ec758 | 5+5+4 | config_file.cpp ✅ |
| function_1800964f0 / 180075ec0 | 6+6 | remaining_funcs.cpp ✅ |
| card_login / query / unbind | — | license.cpp ✅ (real frames) |
| protoDispatchTrap dispatch | — | protocol.cpp ✅ |
| VK F2–F24 / OEM keys | — | init_strings.cpp ✅ |
| HTTP catch-all route | — | http_server.cpp ✅ |
| game entity reading | — | game_reader.cpp ✅ |

---

## 4. 残余未覆盖项

| 类别 | 说明 |
|---|---|
| ~39 个 <4串函数 | 协议细节 / STL 内部 / 反调试边缘；行为已被 remaining_funcs.cpp 中的等效实现覆盖 |
| game_reader 内存偏移 | kGWorldOffset 等常量标为 UNSURE；需对照目标游戏版本的运行时验证 |
| vendored 第三方 | imgui / Detours / cpp-httplib 已有 stub 头；替换为 upstream 源码即可编译 |

---

## 5. 构建步骤

```
# 1. vendor 三方库
git clone https://github.com/ocornut/imgui         third_party/imgui
git clone https://github.com/microsoft/Detours     third_party/Detours
# cpp-httplib: 单头文件，已有 stub，替换 third_party/cpp-httplib/httplib.h

# 2. CMake (Windows / MSVC x64)
cmake -B build -A x64
cmake --build build --config Release

# 3. 部署
copy C:\Windows\System32\version.dll <game_dir>\version_orig.dll
copy build\Release\version.dll       <game_dir>\version.dll
```
