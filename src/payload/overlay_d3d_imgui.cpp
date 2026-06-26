// overlay_d3d_imgui.cpp — 独立透明窗口 + D3D11 + ImGui (原版方案)

#include <winsock2.h>
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <cstdint>
#include <cstring>
#include <string>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

uint8_t* g_sharedMem   = nullptr;
HANDLE   g_sharedEvent = nullptr;

void overlay_thread_main(void*, void*);
void overlay_shutdown() {} // stub
struct OverlayState;
extern void overlay_render_frame(OverlayState*, bool);
extern int  payload_os_build_at_least(int, int);
extern void payload_apply_dpi_quirk();

static IDXGISwapChain*         g_swapChain = nullptr;
static ID3D11Device*           g_d3dDevice = nullptr;
static ID3D11DeviceContext*    g_d3dContext = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static HWND                    g_hWnd = nullptr;
static bool                    g_overlayVisible = true;
static bool                    g_homeWasDown = false;

static void dbg(const char* msg) {
    HANDLE f = CreateFileA("C:\\vlh_debug.txt", FILE_APPEND_DATA, FILE_SHARE_READ,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD w; WriteFile(f, msg, (DWORD)strlen(msg), &w, nullptr);
        WriteFile(f, "\r\n", 2, &w, nullptr); CloseHandle(f);
    }
}

static void CreateRTV() {
    ID3D11Texture2D* bb = nullptr;
    g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb));
    if (bb) { g_d3dDevice->CreateRenderTargetView(bb, nullptr, &g_rtv); bb->Release(); }
}

static LRESULT CALLBACK OverlayWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_overlayVisible && ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return 1;
    switch (msg) {
        case WM_NCHITTEST:
            if (!g_overlayVisible) return HTTRANSPARENT;
            break;
        case WM_SIZE:
            if (g_swapChain && wParam != SIZE_MINIMIZED) {
                if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
                g_swapChain->ResizeBuffers(0, LOWORD(lParam), HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
                CreateRTV();
            }
            return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_KEYMENU) return 0;
            break;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

static bool overlay_init_shared_memory() {
    static const wchar_t kMapName[] = L"VLHSharedMemory";
    static const wchar_t kEventName[] = L"VLHSharedEvent";
    HANDLE hMap = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 0x3234, kMapName);
    if (!hMap) return false;
    g_sharedMem = static_cast<uint8_t*>(MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, 0));
    if (!g_sharedMem) { CloseHandle(hMap); return false; }
    memset(g_sharedMem, 0, 0x3234);
    g_sharedEvent = CreateEventW(nullptr, FALSE, FALSE, kEventName);
    *reinterpret_cast<uint32_t*>(g_sharedMem +  8) = 0x01010101;
    *reinterpret_cast<uint16_t*>(g_sharedMem + 12) = 0x0101;
    *reinterpret_cast<uint8_t*> (g_sharedMem + 14) = 1;
    *reinterpret_cast<uint32_t*>(g_sharedMem + 24) = 0x3ECCCCCD;
    *reinterpret_cast<uint32_t*>(g_sharedMem + 28) = 2;
    *reinterpret_cast<uint32_t*>(g_sharedMem + 32) = 0x42480000;
    *reinterpret_cast<uint8_t*> (g_sharedMem + 36) = 1;
    return true;
}

void overlay_thread_main(void*, void*) {
    dbg("overlay_thread_main START");
    if (!overlay_init_shared_memory()) {
        dbg("overlay_init_shared_memory FAILED");
        return;
    }
    dbg("shared_memory OK");

    SetProcessDPIAware();

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);

    WNDCLASSEXW wc = {};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = OverlayWndProc;
    wc.hInstance     = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"VLHOverlay";
    wc.hCursor       = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    RegisterClassExW(&wc);

    g_hWnd = CreateWindowExW(
        WS_EX_TOPMOST,
        L"VLHOverlay", L"VLH",
        WS_POPUP, 0, 0, sw, sh,
        nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_hWnd) { dbg("CreateWindowExW FAILED"); return; }

    // Per-pixel alpha via DWM (no SetLayeredWindowAttributes — that disables per-pixel alpha)
    MARGINS m = {-1,-1,-1,-1};
    DwmExtendFrameIntoClientArea(g_hWnd, &m);

    DXGI_SWAP_CHAIN_DESC scd = {};
    scd.BufferCount       = 1;
    scd.BufferDesc.Width  = static_cast<UINT>(sw);
    scd.BufferDesc.Height = static_cast<UINT>(sh);
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferDesc.RefreshRate.Numerator   = 60;
    scd.BufferDesc.RefreshRate.Denominator = 1;
    scd.BufferUsage   = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow  = g_hWnd;
    scd.SampleDesc.Count = 1;
    scd.Windowed      = TRUE;
    scd.SwapEffect    = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
        &fl, 1, D3D11_SDK_VERSION, &scd,
        &g_swapChain, &g_d3dDevice, nullptr, &g_d3dContext);
    if (FAILED(hr)) {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
            &fl, 1, D3D11_SDK_VERSION, &scd,
            &g_swapChain, &g_d3dDevice, nullptr, &g_d3dContext);
    }
    if (FAILED(hr)) {
        char buf[64]; sprintf_s(buf, "D3D11 FAILED hr=0x%08X", (unsigned)hr);
        dbg(buf); DestroyWindow(g_hWnd); return;
    }

    CreateRTV();
    ShowWindow(g_hWnd, SW_SHOW);
    UpdateWindow(g_hWnd);
    dbg("D3D11 OK, window shown");

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

    char fontsDir[MAX_PATH]{};
    if (SHGetSpecialFolderPathA(nullptr, fontsDir, CSIDL_FONTS, FALSE)) {
        std::string f1 = std::string(fontsDir) + "\\msyh.ttf";
        std::string f2 = std::string(fontsDir) + "\\simsun.ttc";
        const char* pick = PathFileExistsA(f1.c_str()) ? f1.c_str()
                         : PathFileExistsA(f2.c_str()) ? f2.c_str() : nullptr;
        if (pick) {
            static ImWchar ranges[] = {0x0020,0x00FF, 0x4E00,0x9FAF, 0};
            io.Fonts->AddFontFromFileTTF(pick, 16.f, nullptr, ranges);
        }
    }

    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(g_hWnd);
    ImGui_ImplDX11_Init(g_d3dDevice, g_d3dContext);
    dbg("ImGui OK, entering render loop");

    MSG msg{};
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) goto done;
        }

        // HOME: toggle menu (also toggle click-through)
        SHORT home = GetAsyncKeyState(VK_HOME);
        if ((home & 0x8000) && !g_homeWasDown) {
            g_overlayVisible = !g_overlayVisible;
            dbg(g_overlayVisible ? "HOME toggle: menu visible" : "HOME toggle: menu hidden");
            LONG ex = GetWindowLongW(g_hWnd, GWL_EXSTYLE);
            if (g_overlayVisible)
                ex &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
            else
                ex |=  (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
            SetWindowLongW(g_hWnd, GWL_EXSTYLE, ex);
            SetWindowPos(g_hWnd, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            if (g_overlayVisible) SetForegroundWindow(g_hWnd);
        }
        g_homeWasDown = (home & 0x8000) != 0;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Always render ESP; menu only when visible
        overlay_render_frame(nullptr, g_overlayVisible);

        ImGui::Render();
        const float clear[4] = {0.f, 0.f, 0.f, 0.f};
        g_d3dContext->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_d3dContext->ClearRenderTargetView(g_rtv, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_swapChain->Present(1, 0);
    }
done:
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (g_rtv)       { g_rtv->Release(); }
    if (g_swapChain) { g_swapChain->Release(); }
    if (g_d3dContext){ g_d3dContext->Release(); }
    if (g_d3dDevice) { g_d3dDevice->Release(); }
    DestroyWindow(g_hWnd);
}
