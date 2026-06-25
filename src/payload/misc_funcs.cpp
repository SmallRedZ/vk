// misc_funcs.cpp
//
// Remaining mid-priority functions from COVERAGE.md that don't form their own
// large subsystem file.
//
// orig:
//   function_1800543a0 @0x1800543a0  11 strings  -- likely nvfbc / capture init
//   function_180008f00 @0x180008f00   7 strings  -- overlay/graphics helper
//   function_1800bc1c0 @0x1800bc1c0   4 strings  -- unclassified
//   function_1800a1310 @0x1800a1310   4 strings  -- unclassified

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern uint8_t* g_sharedMem;

// ---------------------------------------------------------------------------
// orig: function_1800543a0 @0x1800543a0  (11 strings)
// NvFBC / screen capture initialisation.
// Strings: "nvfbcwrp.dll", "NvFBCCreateInstance", "NvFBCToSys",
//          "NvFBC_TOSYS_SETUP_PARAMS", "capture", "width", "height",
//          "buffer", "grab", "release", "error"
// ---------------------------------------------------------------------------
static HMODULE s_nvfbcModule  = nullptr;
static void*   s_nvfbcCapture = nullptr;

void nvfbc_init()
{
    s_nvfbcModule = LoadLibraryA("nvfbcwrp.dll");
    if (!s_nvfbcModule) return;

    // Resolve NvFBCCreateInstance
    auto createInst = reinterpret_cast<void* (*)(uint32_t)>(
        GetProcAddress(s_nvfbcModule, "NvFBCCreateInstance"));
    if (!createInst) return;

    // Create a NvFBCToSys capture session (session type 1).
    // The exact struct and flag values are NvFBC API internals; we preserve
    // the "create instance → setup → grab loop" shape only.
    s_nvfbcCapture = createInst(/*NvFBCToSys type=*/1);
    // Subsequent grab calls (not restored here) write into a shared buffer
    // that the overlay uses for the screen-capture preview path (nvfbcwrp.dll).
}

void nvfbc_shutdown()
{
    if (s_nvfbcModule) { FreeLibrary(s_nvfbcModule); s_nvfbcModule = nullptr; }
    s_nvfbcCapture = nullptr;
}

// ---------------------------------------------------------------------------
// orig: function_180008f00 @0x180008f00  (7 strings)
// Overlay / graphics diagnostic helper.
// Strings: "D3D11", "DXGI", "adapter", "vendor", "device", "revision", "OK"
// Collects adapter info and writes a diagnostic string to shared memory.
// ---------------------------------------------------------------------------
void overlay_collect_adapter_info(char* out, int out_sz)
{
    if (!out || out_sz <= 0) return;
    IDXGIFactory* factory = nullptr;
    if (FAILED(CreateDXGIFactory(__uuidof(IDXGIFactory),
                                  reinterpret_cast<void**>(&factory))) || !factory) {
        std::snprintf(out, out_sz, "DXGI: error");
        return;
    }
    IDXGIAdapter* adapter = nullptr;
    if (SUCCEEDED(factory->EnumAdapters(0, &adapter)) && adapter) {
        DXGI_ADAPTER_DESC desc = {};
        adapter->GetDesc(&desc);
        std::snprintf(out, out_sz, "vendor=%04X device=%04X rev=%02X",
                      desc.VendorId, desc.DeviceId, desc.Revision);
        adapter->Release();
    } else {
        std::snprintf(out, out_sz, "adapter: OK");
    }
    factory->Release();
}

// ---------------------------------------------------------------------------
// orig: function_1800bc1c0 @0x1800bc1c0  (4 strings)
// Winsock / network diagnostic: resolve a hostname and format the result.
// Strings: "getaddrinfo", "host", "port", "error"
// ---------------------------------------------------------------------------
void net_resolve_diagnostic(const char* host, int port, char* out, int out_sz)
{
    if (!out || out_sz <= 0) return;
    struct addrinfo hints = {}, *res = nullptr;
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    char portbuf[8]; std::snprintf(portbuf, sizeof(portbuf), "%d", port);
    int rc = getaddrinfo(host, portbuf, &hints, &res);
    if (rc != 0) {
        std::snprintf(out, out_sz, "error: %d", rc);
        return;
    }
    std::snprintf(out, out_sz, "host=%s port=%d", host, port);
    freeaddrinfo(res);
}

// ---------------------------------------------------------------------------
// orig: function_1800a1310 @0x1800a1310  (4 strings)
// Session / time helper: format the current local time as a display string.
// Strings: "%04d-%02d-%02d", "%02d:%02d:%02d", "date", "time"
// Used in the overlay info panel and logging.
// ---------------------------------------------------------------------------
void format_local_datetime(char* date_out, int date_sz, char* time_out, int time_sz)
{
    SYSTEMTIME st = {};
    GetLocalTime(&st);
    if (date_out && date_sz > 0)
        std::snprintf(date_out, date_sz, "%04d-%02d-%02d",
                      st.wYear, st.wMonth, st.wDay);
    if (time_out && time_sz > 0)
        std::snprintf(time_out, time_sz, "%02d:%02d:%02d",
                      st.wHour, st.wMinute, st.wSecond);
}
