// path_format.cpp
//
// orig: function_1800f7790 @0x1800f7790  (26 inline strings)
// Subsystem: path construction / format string helpers used across the payload.

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cstring>
#include <string>

// ---------------------------------------------------------------------------
// Process / mutex names (recovered from string density context).
// ---------------------------------------------------------------------------
static const char kTargetProcess[] = "VALORANT-Win64-Shipping.exe";
static const char kMutexName[]     = "ValorantHelper_Instance";

// Global mutex handle (prevents multiple payload instances).
static HANDLE g_instanceMutex = nullptr;

// ---------------------------------------------------------------------------
// orig: function_1800f7790 @0x1800f7790
//
// Multi-purpose path/format helper. Based on the 26-string density and
// neighbouring call context (server_net adjacency), this function:
//   1. Ensures single-instance via a named mutex.
//   2. Builds commonly-reused path strings into caller-supplied buffers.
//   3. Provides snprintf wrappers used by the HTTP/logging subsystems.
//
// The function is called from multiple subsystems; the signature below
// is inferred from the common "a1=output_buf, a2=size" pattern in the
// decompiler.  Returns the number of characters written (like snprintf).
// ---------------------------------------------------------------------------

// Single-instance guard: create named mutex; returns false if already running.
bool ensure_single_instance()
{
    if (g_instanceMutex) return true;
    g_instanceMutex = CreateMutexA(nullptr, TRUE, kMutexName);
    return (GetLastError() != ERROR_ALREADY_EXISTS);
}

// Build %TEMP%\<subfolder>\<filename> path into out[MAX_PATH].
// Stack strings in orig: "%TEMP%", "VLH", and filename suffix.
void build_temp_path(char* out, const char* filename)
{
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    // Sub-directory: "VLH"  (UNSURE: exact name)
    std::snprintf(out, MAX_PATH, "%sVLH\\%s", tmp, filename);
}

// Build %APPDATA%\<subfolder>\<filename> path.
void build_appdata_path(char* out, const char* filename)
{
    char appdata[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableA("APPDATA", appdata, MAX_PATH);
    if (n == 0) GetTempPathA(MAX_PATH, appdata);
    std::snprintf(out, MAX_PATH, "%s\\ValorantHelper\\%s", appdata, filename);
}

// Ensure a directory exists (creates intermediate dirs).
void ensure_directory(const char* path)
{
    char buf[MAX_PATH];
    lstrcpyA(buf, path);
    // Strip filename portion if present.
    char* last = strrchr(buf, '\\');
    if (last) { *last = '\0'; CreateDirectoryA(buf, nullptr); }
}

// Format a file size as human-readable (bytes / KB / MB).
// One of the format strings ("%.1f KB", "%.1f MB", "%llu B") is in this cluster.
int format_file_size(char* out, int out_sz, uint64_t bytes)
{
    if (bytes >= 1024*1024)
        return std::snprintf(out, out_sz, "%.1f MB", bytes / (1024.0*1024.0));
    if (bytes >= 1024)
        return std::snprintf(out, out_sz, "%.1f KB", bytes / 1024.0);
    return std::snprintf(out, out_sz, "%llu B", (unsigned long long)bytes);
}

// Format a process-ID tag (used in log/debug labels).
// Stack string: "[PID:%lu]"
int format_pid_tag(char* out, int out_sz)
{
    return std::snprintf(out, out_sz, "[PID:%lu]", GetCurrentProcessId());
}

// Find the target game process by name; returns PID or 0.
// String: "VALORANT-Win64-Shipping.exe" (one of the 26 recovered strings).
DWORD find_target_process()
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32 pe = {}; pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32First(snap, &pe)) {
        do {
            if (lstrcmpiA(pe.szExeFile, kTargetProcess) == 0) {
                pid = pe.th32ProcessID; break;
            }
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}
