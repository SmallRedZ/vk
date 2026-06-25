// ============================================================
//  dllmain.cpp — 代理 version.dll 的入口(还原自原始 PE)
//
//  原始映射:
//    entry_point (0x1800e4f80) = _DllMainCRTStartup 桩,reason==DLL_PROCESS_ATTACH(1)
//      时调用 function_1800e5620(载荷初始化),随后跳 _DllMainCRTStartup worker。
//    => 等价于下面的 DllMain:attach 时拉起载荷线程,不阻塞加载器。
//
//  待还原(reconstruction TODO,见 progress.md 优先级):
//    - Payload_Init():对应 function_1800e5620 → 实际初始化链
//        · Winsock 启动 + cpp-httplib HTTP/WebSocket 服务(独立线程)
//        · Detours 安装:Hook DXGI IDXGISwapChain::Present → D3D11 ImGui 覆盖层
//        · 配置加载(注册表 HKCU\...,见 RegCreateKeyExA 调用簇)
//        · 热键/输入循环(GetAsyncKeyState)
//        · NvFBC 屏幕捕获(nvfbcwrp.dll)
// ============================================================
#include <windows.h>

// 由 reconstruction 阶段填充(对应 function_1800e5620 及其调用子树)
void Payload_Init();      // TODO: 还原自 function_1800e5620
void Payload_Shutdown();  // TODO: detach 时清理(卸 Hook、停服务、停线程)

static DWORD WINAPI PayloadThread(LPVOID) {
    Payload_Init();
    return 0;
}

extern "C" BOOL WINAPI DllMain(HINSTANCE hInst, DWORD reason, LPVOID reserved) {
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hInst);
        // 不在加载器锁内做重活:另起线程跑载荷,与原始 entry 行为一致
        CreateThread(nullptr, 0, PayloadThread, nullptr, 0, nullptr);
        break;
    case DLL_PROCESS_DETACH:
        if (reserved == nullptr) {   // 动态卸载(非进程退出)时才清理
            Payload_Shutdown();
        }
        break;
    }
    return TRUE;
}
