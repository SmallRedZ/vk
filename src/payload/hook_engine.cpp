// hook_engine.cpp — Detours hooks: NtGdiDdDDISubmitCommand (one-shot) + IDXGISwapChain::Present

#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include "detours.h"

// ---- NtGdiDdDDISubmitCommand one-shot (original, unchanged) ----------------
namespace {
void*   g_OriginalSubmitCommand = nullptr;
INT_PTR g_armSlotA = 1;
INT_PTR g_armSlotB = 1;
}

static INT_PTR DetourCallback_SubmitCommand(INT_PTR a1) {
    if (g_armSlotA == 1) g_armSlotA = a1;
    if (g_armSlotB == 1) g_armSlotB = a1;
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourDetach(&g_OriginalSubmitCommand,
                 reinterpret_cast<PVOID>(&DetourCallback_SubmitCommand));
    DetourTransactionCommit();
    return reinterpret_cast<INT_PTR>(g_OriginalSubmitCommand);
}

LONG InstallSubmitCommandHook() {
    HMODULE hWin32u = GetModuleHandleA("win32u.dll");
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    g_OriginalSubmitCommand =
        reinterpret_cast<void*>(GetProcAddress(hWin32u, "NtGdiDdDDISubmitCommand"));
    DetourAttach(&g_OriginalSubmitCommand,
                 reinterpret_cast<PVOID>(&DetourCallback_SubmitCommand));
    return DetourTransactionCommit();
}
