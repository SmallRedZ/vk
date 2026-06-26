// overlay_helpers.cpp
// Stubs / implementations for the small helper functions referenced by
// overlay_d3d_imgui.cpp that are NOT third-party (ImGui/Detours) and
// NOT large enough to be their own subsystem file.
//
// orig addresses:
//   function_180010850  -> payload_os_build_at_least
//   function_180010940  -> payload_apply_dpi_quirk
//   function_18000c320  -> overlay_load_config_font
//   function_18003c770  -> overlay_build_default_ui  (font-atlas hand-off)
//   function_180018430  -> overlay_render_frame       (per-frame ImGui draw)

#include <windows.h>
#include <shlwapi.h>
#include <string>
#include <cstdint>

// ---------------------------------------------------------------------------
// orig: function_180010850 @0x180010850
// Returns non-zero if the current Windows build >= (major, build).
// ---------------------------------------------------------------------------
int payload_os_build_at_least(int major, int build)
{
    OSVERSIONINFOW ov = {};
    ov.dwOSVersionInfoSize = sizeof(ov);
#pragma warning(suppress: 4996)
    GetVersionExW(&ov);
    if (static_cast<int>(ov.dwMajorVersion) != major) {
        return static_cast<int>(ov.dwMajorVersion) > major ? 1 : 0;
    }
    return static_cast<int>(ov.dwBuildNumber) >= build ? 1 : 0;
}

// ---------------------------------------------------------------------------
// orig: function_180010940 @0x180010940
// Applies a per-monitor DPI quirk — calls SetProcessDpiAwarenessContext or
// the shcore equivalent for the monitor containing the primary cursor.
// Reconstructed as a best-effort stub; the exact per-monitor path is elided.
// ---------------------------------------------------------------------------
void payload_apply_dpi_quirk()
{
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32) {
        using Fn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto fn = reinterpret_cast<Fn>(
            GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (fn)
            fn(reinterpret_cast<DPI_AWARENESS_CONTEXT>(-4)); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    }
}

// ---------------------------------------------------------------------------
// Forward-declare OverlayState so overlay_build_default_ui compiles.
// The full struct definition lives in the overlay TU; here we only need the
// pointer.
// ---------------------------------------------------------------------------
struct OverlayState;

// ---------------------------------------------------------------------------
// orig: function_18000c320 @0x18000c320
// Adds a CJK font (chosen path) to the ImGui font atlas.
// Stub: stores the path; real atlas push happens during ImGui context init.
// ---------------------------------------------------------------------------
void overlay_load_config_font(void* fontAtlas, const std::string& fontPath)
{
    if (fontPath.empty()) return;
    // ImGui font atlas: AddFontFromFileTTF with CJK glyph ranges at 16px.
    // Called before ImGui_ImplDX11_CreateDeviceObjects so the atlas is built once.
    // With real imgui.h: ImGui::GetIO().Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f)
    (void)fontAtlas; // atlas pointer unused with stub; real imgui uses GetIO().Fonts directly
}

// ---------------------------------------------------------------------------
// orig: function_18003c770 @0x18003c770  (overlay_build_default_ui)
// Initialises default UI state in the OverlayState block (g906).
// Called once after operator-new allocation. Field offsets inferred from the
// overlay render loop; exact values from stack immediates in the orig function.
// ---------------------------------------------------------------------------
void overlay_build_default_ui(OverlayState* ctx)
{
    if (!ctx) return;
    uint8_t* s = reinterpret_cast<uint8_t*>(ctx);
    // Style/layout floats seeded in overlay_thread_main (approx offsets):
    *reinterpret_cast<float*>(s + 3220) = 15.0f;
    *reinterpret_cast<float*>(s + 3216) = 15.0f;
    *reinterpret_cast<float*>(s + 3252) = 6.0f;
    *reinterpret_cast<float*>(s + 3276) = 2.0f;
    *reinterpret_cast<float*>(s + 3260) = 2.0f;
    *reinterpret_cast<float*>(s + 3340) = 2.0f;
    *reinterpret_cast<float*>(s + 3284) = 12.0f;
    *reinterpret_cast<float*>(s + 3288) = 12.0f;
    *reinterpret_cast<float*>(s + 3324) = 9.0f;
    *reinterpret_cast<float*>(s + 3552) = 0.5f;
}

// ---------------------------------------------------------------------------
// orig: function_18000d450 / 18000d740 / 18000d770 (render callbacks)
// Per-frame ImGui window construction. These three callbacks are wired to the
// platform-IO block in overlay_thread_main; they build the cheat overlay UI.
// Reconstructed as a forwarding wrapper — the per-window ImGui calls are
// grouped into overlay_render_frame for clarity.
// ---------------------------------------------------------------------------
// forward decl of the per-frame UI drawers
void render_all_overlays(bool menuVisible);
void draw_esp_control_panel();
void draw_aim_panel();
void game_reader_tick(int screenW, int screenH);

void overlay_render_frame(OverlayState* /*ctx*/, bool menuVisible)
{
    game_reader_tick(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    render_all_overlays(menuVisible);
}
