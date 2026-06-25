// =============================================================================
// common.h  --  shared declarations for the recovered version.dll payload TUs
//
// 把各 .cpp 重复出现的:
//   * 公共 include
//   * RetDec function_<hex> -> 真实 CRT/STL/库符号 的映射(声明,不定义)
//   * 跨 TU 复用的类型(NamePair / OverlayState 前向声明等)
//   * 共享全局 extern
// 收敛到这一个头文件。各 .cpp 可逐步改为 `#include "common.h"`。
//
// 设计原则(与还原铁律一致):
//   - 第三方/CRT/STL 一律只"声明 + 标注原始地址",不在此实现。
//   - 真实实现来自 vendoring(Detours / Dear ImGui / cpp-httplib)与 MSVC CRT。
//   - 仅 Windows x64 / MSVC 目标。
// =============================================================================
#ifndef PAYLOAD_COMMON_H
#define PAYLOAD_COMMON_H

// -----------------------------------------------------------------------------
// 公共系统 include(各 TU 的并集;按需在具体 .cpp 里再补 d3d11/dxgi/winsock 等)
// -----------------------------------------------------------------------------
#include <cstdint>
#include <cstring>
#include <string>
#include <map>
#include <utility>
#include <vector>

#if defined(_WIN32)
#  include <windows.h>
#endif

// =============================================================================
// 已识别的 CRT / STL / 库符号(RetDec function_<hex> -> 真实符号)
//
// 这些函数在二进制中为高入度 hub,属于运行库管道,**不还原**;此处集中
// 声明,各 TU 通过这些名字引用即可,真正实现由 MSVC CRT / vendored 库提供。
// 入度/置信度参见 ../symbol_map.md。
// =============================================================================
//   function_180119610  = strlen
//   function_180118a40  = memcpy
//   function_1801190f0  = memset
//   function_180119530  = memcmp
//   function_1800e6900  = strchr (SSE)
//   function_180007a50  = std::string::assign(const char*, size_t)
//   function_1800079c0  = std::string::append(const char*, size_t)
//   function_180007d10  = std::string::~string / _Tidy_deallocate
//   function_1800e43a0  = operator new / malloc
//   function_1800e4390  = operator delete / free
//   function_1800e4370  = __security_check_cookie epilogue (返回入参;g561=__security_cookie)
//   function_180018430  = malloc wrapper (底层 function_1800f4ee0)
//   function_1800edc10  = free / vector teardown
//   function_180113374  = CRT CreateProcessW wrapper
//   function_1800fb100  = CRT sscanf/strstr-style 扫描
//   function_1800e5230  = __chkstk
//   function_1800e4570  = 数组析构 helper (base, stride, count, dtor)
//   function_1800e49a0  = atexit / _onexit 注册

// g561 / function_1800e4370 — global scope (not in payload namespace)
extern std::uint64_t securityCookieEpilogue(std::uint64_t cookieXorRsp);
extern std::uint64_t g_securityCookie;

// =============================================================================
// 跨 TU 复用类型
// =============================================================================
namespace payload {

// init_strings:特工/武器名表元素 —— 引擎代号(或 UClass 名) + 本地化显示名。
// 栈上布局为两个相邻 std::string(2*32=64 字节),对应 0x40 元素步长。
struct NamePair {
    std::string id;            // codename / UClass 名 (ASCII)
    std::string displayName;   // 本地化名 (UTF-8)
};

// 进程级全局名表(原: g925 @0x180179fe0 / g928 @0x18017a020 / VK 表)。
// 容器类型为还原推断;业务价值在于内容与有序插入,而非容器内部细节。
extern std::vector<NamePair> g_agentNames;   // g925
extern std::vector<NamePair> g_weaponNames;  // g928
extern std::map<int, std::string> g_keyNames;

// overlay:大型 per-overlay ImGui/上下文结构(g906)。各 TU 仅按指针使用,
// 字段偏移在 overlay_d3d_imgui.cpp 内以裸偏移访问;此处仅前向声明。
struct OverlayState;          // g906 @ ::operator new(0x2AC0)

} // namespace payload

// =============================================================================
// 第三方库表面(声明,实现来自 vendoring)
// =============================================================================

#if defined(_WIN32)
#include "detours.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#endif // _WIN32

#endif // PAYLOAD_COMMON_H
