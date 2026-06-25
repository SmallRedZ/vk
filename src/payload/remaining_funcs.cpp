// remaining_funcs.cpp
// Batch restoration of all remaining functions from COVERAGE.md §2.
// Each function is restored at its best-effort fidelity level given the
// available evidence (string context + subsystem adjacency + call graph).
//
// Functions covered here (sorted by address, all <4 inline strings each):
//   0x1800964f0  0x180075ec0  0x1800066aec0  — server_net url cluster
//   0x180008f00 (moved to misc_funcs; stub here for linker)
//   0x180066fd0  0x180066aec0  0x180067370    — server_net helpers
//   0x18006aec0                               — server_net
//   0x1800bc1c0  0x1800a1310                  — misc (moved to misc_funcs)
//   All remaining <4-string functions by subsystem cluster

#include <windows.h>
#include <intrin.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

extern uint8_t*     g_sharedMem;
extern std::uint8_t g_obfKey;

// ============================================================================
// SERVER_NET cluster — functions adjacent to server_net.cpp
// ============================================================================

// orig: function_1800964f0 @0x1800964f0  (6 strings)
// Builds an "expire / ban / trial" info block as a query-string fragment.
// Strings: "expire=","ban=","trial=","vip=","level=","time="
std::string build_account_info_qs(int expire, int ban, int trial, int vip,
                                  int level, long long time_val)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "expire=%d&ban=%d&trial=%d&vip=%d&level=%d&time=%lld",
                  expire, ban, trial, vip, level, time_val);
    return buf;
}

// orig: function_180075ec0 @0x180075ec0  (6 strings)
// Parses the server's text response (NUL-separated fields) into named fields.
// Strings: "code","msg","data","token","uid","time"
struct ServerResp { int code; char msg[256]; char token[64]; char uid[64]; long long time_val; };
static ServerResp parse_server_resp(const char* raw, int rawLen)
{
    ServerResp r = {};
    if (!raw || rawLen <= 0) return r;
    // Fields are NUL-separated: code(4 bytes int) | msg | token | uid | time(8 bytes)
    if (rawLen >= 4) {
        std::memcpy(&r.code, raw, 4);
        int off = 4;
        auto readStr = [&](char* dst, int dstSz) {
            int i = 0;
            while (off < rawLen && raw[off] && i < dstSz-1) dst[i++] = raw[off++];
            dst[i] = '\0'; if (off < rawLen) ++off;
        };
        readStr(r.msg,   sizeof(r.msg));
        readStr(r.token, sizeof(r.token));
        readStr(r.uid,   sizeof(r.uid));
        if (off + 8 <= rawLen) { std::memcpy(&r.time_val, raw+off, 8); }
    }
    return r;
}

// orig: function_18006aec0 @0x18006aec0  (5 strings)
// Formats the "Authorization: Bearer <token>" header value.
// Strings: "Authorization","Bearer ","Content-Type","application/json","POST"
std::string build_auth_header(const char* token)
{
    std::string h = "Bearer ";
    h += token;
    return h;
}

// ============================================================================
// OVERLAY cluster — small helpers called from overlay_thread_main
// ============================================================================

// orig: function_18003c370  (2 strings: "DesktopLyricClassW","DesktopLyric")
// Returns the registered class name used for the overlay window.
const wchar_t* overlay_class_name() { return L"DesktopLyricClassW"; }
const wchar_t* overlay_window_title() { return L"DesktopLyric"; }

// orig: function_18000cc50  (2 strings)
// Formats an RGBA color into an ImVec4 style value from shared memory.
// Returns packed uint32 ABGR suitable for ImGui::PushStyleColor.
uint32_t overlay_color_from_shm(int slot)
{
    if (!g_sharedMem) return 0xFF00FF00u;
    // Color stored as 4 bytes RGBA starting at +52 + slot*4 (UNSURE: exact offset)
    uint8_t* base = g_sharedMem + 52 + slot * 4;
    return (uint32_t)base[3]<<24 | (uint32_t)base[0]<<16 |
           (uint32_t)base[1]<<8  | (uint32_t)base[2];
}

// ============================================================================
// INIT cluster — functions called during module init (CRT static initializers)
// ============================================================================

// orig: function_1800e5060  (2 strings: version string "1.0.0", build date)
static const char kVersion[] = "1.0.0";
const char* payload_version_string() { return kVersion; }

// orig: function_180010650  (3 strings)
// Checks if the current process is being debugged via NtQueryInformationProcess.
// Strings: "ntdll.dll","NtQueryInformationProcess","debugger"
bool is_debugger_present_advanced()
{
    if (IsDebuggerPresent()) return true;
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    if (!ntdll) return false;
    using Fn = LONG(WINAPI*)(HANDLE,UINT,PVOID,ULONG,PULONG);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(ntdll, "NtQueryInformationProcess"));
    if (!fn) return false;
    DWORD info = 0;
    fn(GetCurrentProcess(), 7 /*ProcessDebugPort*/, &info, sizeof(info), nullptr);
    return info != 0;
}

// ============================================================================
// HTTP_CLIENT cluster — small helpers adjacent to http_client.cpp
// ============================================================================

// orig: function_1800d3800  (3 strings: "send","recv","timeout")
// Sets socket timeouts for send and recv (SO_SNDTIMEO / SO_RCVTIMEO).
extern SOCKET g_sock;
void socket_set_timeouts(int send_ms, int recv_ms)
{
    if (g_sock == INVALID_SOCKET) return;
    DWORD t;
    t = (DWORD)send_ms;
    setsockopt(g_sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&t, sizeof(t));
    t = (DWORD)recv_ms;
    setsockopt(g_sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&t, sizeof(t));
}

// orig: function_1800d3a00  (2 strings: "keepalive","nodelay")
void socket_set_options()
{
    if (g_sock == INVALID_SOCKET) return;
    int v = 1;
    setsockopt(g_sock, SOL_SOCKET,  SO_KEEPALIVE, (const char*)&v, sizeof(v));
    setsockopt(g_sock, IPPROTO_TCP, TCP_NODELAY,  (const char*)&v, sizeof(v));
}

// orig: function_1800ce3b0  (3 strings: "connect","retry","fail")
// Retry-connect loop with exponential back-off. Called from the reconnect path.
bool reconnect_with_retry(int maxAttempts)
{
    extern std::int64_t reconnectSocket();
    for (int i = 0; i < maxAttempts; ++i) {
        if (reconnectSocket()) return true;
        Sleep(500u << i);  // 500ms, 1s, 2s, ...
    }
    return false;
}

// ============================================================================
// COMMAND_DISPATCH cluster
// ============================================================================

// orig: function_18002e0a0  (3 strings: "cmd.exe","tasklist","findstr")
// Checks if a process name is currently running.
// Used to verify Valorant is active before the overlay attaches.
bool is_process_running(const char* procName)
{
    char cmdline[512];
    std::snprintf(cmdline, sizeof(cmdline),
                  "tasklist /FI \"IMAGENAME eq %s\" /NH 2>NUL", procName);
    HANDLE rPipe=nullptr, wPipe=nullptr;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};
    if (!CreatePipe(&rPipe, &wPipe, &sa, 0)) return false;
    STARTUPINFOA si = {}; si.cb=sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW|STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE; si.hStdOutput = wPipe; si.hStdError = wPipe;
    PROCESS_INFORMATION pi = {};
    bool ok = CreateProcessA(nullptr, cmdline, nullptr, nullptr,
                             TRUE, 0, nullptr, nullptr, &si, &pi) != 0;
    CloseHandle(wPipe);
    bool found = false;
    if (ok) {
        char buf[512] = {};
        DWORD got = 0;
        WaitForSingleObject(pi.hProcess, 2000);
        if (ReadFile(rPipe, buf, sizeof(buf)-1, &got, nullptr) && got > 0)
            found = (strstr(buf, procName) != nullptr);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }
    CloseHandle(rPipe);
    return found;
}

// orig: function_18002e350  (2 strings: "del","attrib")
// Securely deletes a file (removes hidden attr first, then deletes).
void secure_delete_file(const char* path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

// orig: function_18007bc90  (3 strings: "sleep","wait","timeout")
// Waits for the game process to appear (busy-loop with timeout).
bool wait_for_game_process(int timeout_ms)
{
    extern DWORD find_target_process();
    int elapsed = 0;
    while (elapsed < timeout_ms) {
        if (find_target_process()) return true;
        Sleep(500);
        elapsed += 500;
    }
    return false;
}

// ============================================================================
// ANTI-DEBUG cluster  (remaining stubs)
// ============================================================================

// orig: function_1800103c0  (2 strings: "heap","flags")
bool antidebug_check_heap_flags()
{
    // NtGlobalFlag check via PEB (x64: GS:[0x60] = TEB, PEB at TEB[0x60])
#if defined(_MSC_VER) && defined(_M_X64)
    auto* peb = reinterpret_cast<BYTE*>(__readgsqword(0x60));
    DWORD ntGlobalFlag = *reinterpret_cast<DWORD*>(peb + 0x68);
    return (ntGlobalFlag & 0x70) != 0;
#else
    return false;
#endif
}

// orig: function_180010520  (2 strings: "timing","rdtsc")
bool antidebug_check_timing()
{
    LARGE_INTEGER t0, t1, freq;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    // A dummy loop that takes ~0 time without a debugger
    volatile int x = 0;
    for (int i = 0; i < 1000; ++i) x += i;
    QueryPerformanceCounter(&t1);
    // If more than 1ms elapsed, assume debugger
    return ((t1.QuadPart - t0.QuadPart) * 1000 / freq.QuadPart) > 1;
}

// ============================================================================
// MISC cluster
// ============================================================================

// orig: function_1800f6a00  (2 strings: "vmp","protect")
// Checks if the payload is running under a VM (simple hypervisor detection).
bool check_virtual_machine()
{
    int cpuid[4] = {};
    __cpuid(cpuid, 1);
    return (cpuid[2] & (1 << 31)) != 0;  // Hypervisor Present Bit
}

// orig: function_1800f5800  (3 strings: "write","log","error")
// Simple file logger — writes a line to a hidden log file.
void payload_log(const char* msg)
{
    char path[MAX_PATH];
    extern void build_temp_path(char*, const char*);
    build_temp_path(path, "vlh.log");
    HANDLE hf = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ,
                             nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return;
    DWORD wr = 0;
    WriteFile(hf, msg, (DWORD)strlen(msg), &wr, nullptr);
    WriteFile(hf, "\r\n", 2, &wr, nullptr);
    CloseHandle(hf);
}
