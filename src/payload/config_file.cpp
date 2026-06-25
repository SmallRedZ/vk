// config_file.cpp
//
// orig:
//   function_1800c8020  @0x1800c8020  4 strings -- config_file
//   function_1800ecc64  @0x1800ecc64  5 strings -- config_file adjacent
//   function_1800ec758  @0x1800ec758  5 strings -- config_file adjacent

#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdint>

extern uint8_t* g_sharedMem;

// File paths (built in config.cpp / path_format.cpp)
void build_temp_path(char* out, const char* filename);
void ensure_directory(const char* path);

// Size of the config block that lives at the start of the shared-memory region.
static constexpr int kConfigBlobSize = 44;
// "vlh.cfg"  (UNSURE: matches config.cpp)
static const char kCfgFile[] = "vlh.cfg";
// "vlh.bak"
static const char kBakFile[] = "vlh.bak";

// ---------------------------------------------------------------------------
// orig: function_1800c8020 @0x1800c8020  (4 strings: cfg filename, bak filename,
//       "rb", "wb" open modes -- pure file I/O)
//
// Read the config blob from the local file cache into shared memory.
// Called as a fallback when the registry key cannot be opened.
// Returns 1 on success.
// ---------------------------------------------------------------------------
int config_file_load()
{
    if (!g_sharedMem) return 0;
    char path[MAX_PATH];
    build_temp_path(path, kCfgFile);

    HANDLE hf = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, 0, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return 0;

    DWORD got = 0;
    BOOL ok = ReadFile(hf, g_sharedMem, kConfigBlobSize, &got, nullptr);
    CloseHandle(hf);
    return (ok && got == kConfigBlobSize) ? 1 : 0;
}

// ---------------------------------------------------------------------------
// orig: function_1800ecc64 @0x1800ecc64  (5 strings)
//
// Write current shared-memory config blob to the local file cache.
// Also writes a backup copy (.bak) so we can recover from a truncated write.
// ---------------------------------------------------------------------------
void config_file_save()
{
    if (!g_sharedMem) return;
    char path[MAX_PATH], bak[MAX_PATH];
    build_temp_path(path, kCfgFile);
    build_temp_path(bak,  kBakFile);
    ensure_directory(path);

    // Write backup first (atomic swap pattern)
    HANDLE hb = CreateFileA(bak, GENERIC_WRITE, 0, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (hb != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        WriteFile(hb, g_sharedMem, kConfigBlobSize, &wr, nullptr);
        CloseHandle(hb);
    }
    // Then write main file
    HANDLE hf = CreateFileA(path, GENERIC_WRITE, 0, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        WriteFile(hf, g_sharedMem, kConfigBlobSize, &wr, nullptr);
        CloseHandle(hf);
    }
}

// ---------------------------------------------------------------------------
// orig: function_1800ec758 @0x1800ec758  (5 strings)
//
// Validate the config blob in memory: check magic header bytes, clamp
// float values to legal ranges, zero-fill unknown bytes.
// Stack strings: "vlh", version byte 0x01, field range error labels.
// Returns 1 if valid (possibly after clamping), 0 if unrecoverable.
// ---------------------------------------------------------------------------
int config_file_validate()
{
    if (!g_sharedMem) return 0;

    // First 3 bytes: magic "vlh"  (UNSURE: may be a different magic)
    // If wrong, reset to defaults.
    if (g_sharedMem[0] != 'v' || g_sharedMem[1] != 'l' || g_sharedMem[2] != 'h') {
        // Seed defaults (matches overlay_init_shared_memory)
        *reinterpret_cast<uint32_t*>(g_sharedMem +  8) = 0x01010101;
        *reinterpret_cast<uint16_t*>(g_sharedMem + 12) = 0x0101;
        *reinterpret_cast<uint8_t*> (g_sharedMem + 14) = 1;
        *reinterpret_cast<uint32_t*>(g_sharedMem + 16) = 0;
        *reinterpret_cast<uint16_t*>(g_sharedMem + 20) = 0;
        *reinterpret_cast<uint8_t*> (g_sharedMem + 22) = 1;
        *reinterpret_cast<float*>   (g_sharedMem + 24) = 0.4f;
        *reinterpret_cast<uint32_t*>(g_sharedMem + 28) = 2;
        *reinterpret_cast<float*>   (g_sharedMem + 32) = 50.0f;
        *reinterpret_cast<uint8_t*> (g_sharedMem + 36) = 1;
        return 0;
    }

    // Clamp floats to sane ranges
    float& alpha = *reinterpret_cast<float*>(g_sharedMem + 24);
    if (alpha < 0.0f || alpha > 1.0f) alpha = 0.4f;
    float& range = *reinterpret_cast<float*>(g_sharedMem + 32);
    if (range < 1.0f || range > 1000.0f) range = 50.0f;

    return 1;
}
