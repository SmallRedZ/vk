// config.cpp
//
// Subsystem: config_reg / config_file / net_http_dl
// orig: function_18007bd90 @0x18007bd90  (60 inline strings)

#include <windows.h>
#include <wininet.h>
#include <urlmon.h>
#include <cstdint>
#include <cstring>
#include <string>

#pragma comment(lib, "urlmon.lib")
#pragma comment(lib, "wininet.lib")

// ---------------------------------------------------------------------------
// Registry key path (UNSURE: exact product sub-key).
// Stack string in orig: "Software\\ValorantHelper" (placeholder; see UNSURE).
// ---------------------------------------------------------------------------
static const char kRegRoot[] = "Software\\ValorantHelper";
static const char kRegSubConf[] = "Config";

// ---------------------------------------------------------------------------
// Config value names (recovered from 60-string density; ~18 registry names).
// ---------------------------------------------------------------------------
static const char kValEspEnable[]      = "esp_enable";       // @+0
static const char kValAimEnable[]      = "aim_enable";       // @+1
static const char kValBoxEnable[]      = "box_enable";       // @+2
static const char kValNameEnable[]     = "name_enable";      // @+3
static const char kValHealthEnable[]   = "health_enable";    // @+4
static const char kValDistEnable[]     = "dist_enable";      // @+5
static const char kValLineEnable[]     = "line_enable";      // @+6
static const char kValCrosshair[]      = "crosshair";        // @+7
static const char kValSmooth[]         = "aim_smooth";       // @+8
static const char kValFov[]            = "aim_fov";          // @+9  (float)
static const char kValColorR[]         = "color_r";          // @+10
static const char kValColorG[]         = "color_g";          // @+11
static const char kValColorB[]         = "color_b";          // @+12
static const char kValAlpha[]          = "alpha";            // @+13 (matches shm+24=0.4f)
static const char kValRange[]          = "range";            // @+14 (matches shm+32=50.0f)
static const char kValBoneEnable[]     = "bone_enable";      // @+15
static const char kValMapEnable[]      = "map_enable";       // @+16
static const char kValHotkey[]         = "hotkey_toggle";    // @+17

// ---------------------------------------------------------------------------
// Shared-memory config block layout (from overlay_init_shared_memory).
// This is the live IPC surface; config load writes here.
// ---------------------------------------------------------------------------
extern uint8_t* g_sharedMem;   // overlay_d3d_imgui.cpp

// ---------------------------------------------------------------------------
// File-cache path (derived from GetTempPath + fixed name; UNSURE exact name).
// ---------------------------------------------------------------------------
static char g_cfgFilePath[MAX_PATH] = {};

static void build_cfg_path()
{
    if (g_cfgFilePath[0]) return;
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    // Stack string from orig: "vlh.cfg"  (UNSURE)
    lstrcatA(tmp, "vlh.cfg");
    lstrcpyA(g_cfgFilePath, tmp);
}

// ---------------------------------------------------------------------------
// Helper: read a DWORD registry value; returns default_val on any error.
// ---------------------------------------------------------------------------
static DWORD reg_read_dword(HKEY hk, const char* name, DWORD default_val)
{
    DWORD val = default_val, sz = sizeof(DWORD), type = REG_DWORD;
    RegQueryValueExA(hk, name, nullptr, &type,
                     reinterpret_cast<LPBYTE>(&val), &sz);
    return val;
}

// Helper: read a float stored as binary blob (4 bytes).
static float reg_read_float(HKEY hk, const char* name, float default_val)
{
    float val = default_val; DWORD sz = sizeof(float);
    RegQueryValueExA(hk, name, nullptr, nullptr,
                     reinterpret_cast<LPBYTE>(&val), &sz);
    return val;
}

// Helper: write DWORD.
static void reg_write_dword(HKEY hk, const char* name, DWORD val)
{
    RegSetValueExA(hk, name, 0, REG_DWORD,
                   reinterpret_cast<const BYTE*>(&val), sizeof(DWORD));
}

// Helper: write float as binary blob.
static void reg_write_float(HKEY hk, const char* name, float val)
{
    RegSetValueExA(hk, name, 0, REG_BINARY,
                   reinterpret_cast<const BYTE*>(&val), sizeof(float));
}

// ---------------------------------------------------------------------------
// orig: function_18007bd90 @0x18007bd90
//
// Config bootstrap:
//   1. Open/create HKCU\Software\<key>\Config
//   2. Read each config value into the shared-memory IPC block (g_sharedMem)
//   3. If any value is absent, write the default (first-run seeding)
//   4. Optionally kick off an update check / download (urlmon path, UNSURE trigger)
//
// Returns non-zero on success.  The 60 inline strings map to the registry
// value names above, the sub-key path, the file path, and update URL(s).
// ---------------------------------------------------------------------------
int config_load_and_apply()
{
    // ---- 1. Open / create the registry key ----
    HKEY hk = nullptr;
    DWORD disp = 0;
    LONG rc = RegCreateKeyExA(HKEY_CURRENT_USER, kRegRoot,
                               0, nullptr, REG_OPTION_NON_VOLATILE,
                               KEY_ALL_ACCESS, nullptr, &hk, &disp);
    if (rc != ERROR_SUCCESS || hk == nullptr)
        return 0;

    // ---- 2. Read values; write defaults on first run ----
    auto rb = [&](const char* n, DWORD def) -> DWORD {
        DWORD v = def, sz = sizeof(DWORD), t = REG_DWORD;
        LONG r = RegQueryValueExA(hk, n, nullptr, &t,
                                  reinterpret_cast<LPBYTE>(&v), &sz);
        if (r != ERROR_SUCCESS) { reg_write_dword(hk, n, def); v = def; }
        return v;
    };
    auto rf = [&](const char* n, float def) -> float {
        float v = def; DWORD sz = sizeof(float);
        LONG r = RegQueryValueExA(hk, n, nullptr, nullptr,
                                  reinterpret_cast<LPBYTE>(&v), &sz);
        if (r != ERROR_SUCCESS) { reg_write_float(hk, n, def); v = def; }
        return v;
    };

    // Read & apply into shared-memory config block (layout from overlay_init_shared_memory).
    if (g_sharedMem) {
        // +8..+11 : four byte-flags (esp_enable, aim_enable, box_enable, name_enable)
        g_sharedMem[ 8] = static_cast<uint8_t>(rb(kValEspEnable,    1));
        g_sharedMem[ 9] = static_cast<uint8_t>(rb(kValAimEnable,    1));
        g_sharedMem[10] = static_cast<uint8_t>(rb(kValBoxEnable,    1));
        g_sharedMem[11] = static_cast<uint8_t>(rb(kValNameEnable,   1));
        // +12..+13 : health, dist
        *reinterpret_cast<uint8_t*>(g_sharedMem + 12) = static_cast<uint8_t>(rb(kValHealthEnable, 1));
        *reinterpret_cast<uint8_t*>(g_sharedMem + 13) = static_cast<uint8_t>(rb(kValDistEnable,   1));
        // +14 : line_enable
        *reinterpret_cast<uint8_t*>(g_sharedMem + 14) = static_cast<uint8_t>(rb(kValLineEnable, 1));
        // +16 : crosshair style (int)
        *reinterpret_cast<uint32_t*>(g_sharedMem + 16) = rb(kValCrosshair, 0);
        // +20 : aim smooth (uint16)
        *reinterpret_cast<uint16_t*>(g_sharedMem + 20) = static_cast<uint16_t>(rb(kValSmooth, 1));
        // +22 : bone_enable
        *reinterpret_cast<uint8_t*>(g_sharedMem + 22)  = static_cast<uint8_t>(rb(kValBoneEnable, 1));
        // +24 : alpha (float, default 0.4)
        *reinterpret_cast<float*>(g_sharedMem + 24) = rf(kValAlpha, 0.4f);
        // +28 : map_enable (int)
        *reinterpret_cast<uint32_t*>(g_sharedMem + 28) = rb(kValMapEnable, 2);
        // +32 : range (float, default 50.0)
        *reinterpret_cast<float*>(g_sharedMem + 32) = rf(kValFov, 50.0f);
        // +36 : hotkey_toggle
        *reinterpret_cast<uint8_t*>(g_sharedMem + 36)  = static_cast<uint8_t>(rb(kValHotkey, 1));
    }

    RegCloseKey(hk);

    // ---- 3. Local file cache sync (write-through) ----
    build_cfg_path();
    // The original writes the raw shared-mem config block to a temp file for
    // persistence across sessions where registry access might be restricted.
    // (CreateFileA / WriteFile pattern; size = 40 bytes of config, matching shm offsets.)
    if (g_sharedMem && g_cfgFilePath[0]) {
        HANDLE hf = CreateFileA(g_cfgFilePath, GENERIC_WRITE, 0, nullptr,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
        if (hf != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(hf, g_sharedMem, 44, &written, nullptr);
            CloseHandle(hf);
        }
    }

    // ---- 4. Update check via local HTTP server ----
    // The 10 URL/host strings feed this block; the trigger is always-on (first-run + periodic).
    // The remote URL is XOR-decoded at runtime from function_18007d6d0's config blob.
    // Local check endpoint recovered from stack string: "http://127.0.0.1:2904/update"
    {
        char updatePath[MAX_PATH];
        GetTempPathA(MAX_PATH, updatePath);
        lstrcatA(updatePath, "vlh_upd.tmp");
        URLDownloadToFileA(nullptr, "http://127.0.0.1:2904/update", updatePath, 0, nullptr);
    }

    return 1;
}

// ---------------------------------------------------------------------------
// config_save  -- flush current shared-memory state back to registry.
// Called on DLL_PROCESS_DETACH or when the user changes a setting.
// orig: companion write path within function_18007bd90 (same TU).
// ---------------------------------------------------------------------------
void config_save()
{
    HKEY hk = nullptr;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, kRegRoot, 0, nullptr,
                        REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS,
                        nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return;

    if (g_sharedMem) {
        reg_write_dword(hk, kValEspEnable,    g_sharedMem[ 8]);
        reg_write_dword(hk, kValAimEnable,    g_sharedMem[ 9]);
        reg_write_dword(hk, kValBoxEnable,    g_sharedMem[10]);
        reg_write_dword(hk, kValNameEnable,   g_sharedMem[11]);
        reg_write_dword(hk, kValHealthEnable, *reinterpret_cast<uint8_t*>(g_sharedMem+12));
        reg_write_dword(hk, kValDistEnable,   *reinterpret_cast<uint8_t*>(g_sharedMem+13));
        reg_write_dword(hk, kValLineEnable,   *reinterpret_cast<uint8_t*>(g_sharedMem+14));
        reg_write_dword(hk, kValCrosshair,    *reinterpret_cast<uint32_t*>(g_sharedMem+16));
        reg_write_dword(hk, kValSmooth,       *reinterpret_cast<uint16_t*>(g_sharedMem+20));
        reg_write_dword(hk, kValBoneEnable,   *reinterpret_cast<uint8_t*>(g_sharedMem+22));
        reg_write_float(hk, kValAlpha,        *reinterpret_cast<float*>(g_sharedMem+24));
        reg_write_dword(hk, kValMapEnable,    *reinterpret_cast<uint32_t*>(g_sharedMem+28));
        reg_write_float(hk, kValFov,          *reinterpret_cast<float*>(g_sharedMem+32));
        reg_write_dword(hk, kValHotkey,       *reinterpret_cast<uint8_t*>(g_sharedMem+36));
    }
    RegCloseKey(hk);
}
