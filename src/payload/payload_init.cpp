// payload_init.cpp
// Implements Payload_Init / Payload_Shutdown declared in dllmain.cpp.
//
// orig: function_1800e5620 @0x1800e5620 — the payload initialisation function
//       called from the DLL_PROCESS_ATTACH thread (PayloadThread in dllmain.cpp).
//
// Observed call sequence (recovered from RetDec cross-references):
//   1. InitAgentNames()              function_180001000
//   2. InitWeaponNames()             function_180002130
//   3. InitKeyNames()                function_180002e00
//   4. InstallSubmitCommandHook()    function_180005d30
//   5. overlay_thread_main (thread)  function_180009f20  — spin a dedicated thread
//   6. payload_http_server_main      function_18007d6d0  — HTTP server (blocks)
//
// Shutdown path (DLL_PROCESS_DETACH): stop the HTTP server thread and detach hooks.

#include <windows.h>
#include <cstdint>

// ---------------------------------------------------------------------------
// Declarations for entry points defined in the sibling TUs.
// ---------------------------------------------------------------------------

// init_strings.cpp
namespace payload {
void InitAgentNames();
void InitWeaponNames();
void InitKeyNames();
} // namespace payload

// config.cpp
int  config_load_and_apply();
void config_save();

// path_format.cpp
bool ensure_single_instance();

// hook_engine.cpp
LONG InstallSubmitCommandHook();

// hook_engine.cpp / overlay_d3d_imgui.cpp
void overlay_thread_main(void*, void*);
void overlay_shutdown();

// http_server.cpp
void payload_http_server_main(std::uint64_t thread_arg);

// ---------------------------------------------------------------------------
// Thread entry wrappers
// ---------------------------------------------------------------------------
static DWORD WINAPI OverlayThread(LPVOID)
{
    overlay_thread_main(nullptr, nullptr);
    return 0;
}
static HANDLE g_overlayThread    = nullptr;
static HANDLE g_httpServerThread = nullptr;

static DWORD WINAPI HttpServerThread(LPVOID)
{
    payload_http_server_main(0);
    return 0;
}

// ---------------------------------------------------------------------------
// Payload_Init
// orig: function_1800e5620 @0x1800e5620
//
// Called from DllMain -> PayloadThread (see dllmain.cpp). Must NOT be called
// under the loader lock.
// ---------------------------------------------------------------------------
void Payload_Init()
{
    if (!ensure_single_instance()) return;  // path_format: one-instance guard

    payload::InitAgentNames();
    payload::InitWeaponNames();
    payload::InitKeyNames();

    config_load_and_apply();              // config: registry → shared-memory

    InstallSubmitCommandHook();

    g_overlayThread    = CreateThread(nullptr, 0, OverlayThread,    nullptr, 0, nullptr);
    g_httpServerThread = CreateThread(nullptr, 0, HttpServerThread, nullptr, 0, nullptr);
}

// ---------------------------------------------------------------------------
// Payload_Shutdown
// Called from DllMain -> DLL_PROCESS_DETACH (dynamic unload only).
// ---------------------------------------------------------------------------
void Payload_Shutdown()
{
    overlay_shutdown();
    if (g_overlayThread) {
        WaitForSingleObject(g_overlayThread, 500);
        CloseHandle(g_overlayThread);
        g_overlayThread = nullptr;
    }
    if (g_httpServerThread) {
        WaitForSingleObject(g_httpServerThread, 500);
        CloseHandle(g_httpServerThread);
        g_httpServerThread = nullptr;
    }
}
