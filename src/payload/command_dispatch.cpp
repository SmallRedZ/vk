// command_dispatch.cpp
//
// Restored business logic for the "command_dispatch" subsystem of the
// AheadLib proxy version.dll payload.
//
// Scope: process / shell command execution and the file-drop / cleanup
// helpers that the payload uses. Third-party / CRT / STL helpers are treated
// as known APIs and are NOT reimplemented here (per restoration ground rules).
//
// Known library symbols referenced (do not expand):
//   function_180119610  = strlen
//   function_180007a50  = std::string::assign(const char*, size_t)
//   function_180007d10  = std::string dtor / _Tidy_deallocate
//   function_1800e43a0  = operator new / malloc
//   function_1800e4390  = operator delete / free
//   function_180118a40  = memcpy
//   function_180018430  = malloc wrapper (function_1800f4ee0 == malloc)
//   function_180119530  = memcmp
//   function_1800e6900  = strchr (SSE)
//   function_1800fb100  = CRT sscanf/strstr-style format scan ("cls")
//   function_1801190f0  = memset
//   function_180113374  = CRT __crtCreateProcessW wrapper (CreateProcessW)
//
// Anchors handled in this file:
//   function_1800ce090  -> run_wmic_get_baseboard_serial   (business logic)
//   function_18002e1e0  -> shell_open                      (business logic)
//   function_18007d6d0  -> (only the command-dispatch slice: delete proxy stub
//                          + launch default browser to the local server)
//   function_180113374  -> CRT CreateProcessW wrapper      (library, NOT restored)

#include <windows.h>
#include <string>
#include <cstdint>
#include <cstring>

#include <cstdlib>
#include <cstdio>

// ===========================================================================
// orig: function_1800ce090 @0x1800ce090
//
// Spawns `wmic BaseBoard get SerialNumber` through an anonymous pipe, reads the
// child's stdout, strips the leading "cls" token and the wmic column header
// line ("SerialNumber\r\n"), trims whitespace, and copies the resulting serial
// string into the caller-supplied buffer.
//
// Original signature: function_1800ce090(int64_t* a1, a2, a3, a4)
//   a1 = output buffer (receives the trimmed serial number)
//   a2 = maximum number of output bytes to copy (capacity, was 260)
//   a3/a4 = unused scratch (RetDec artifacts; a3 also 260, a4 uninitialized)
//
// Recovered command line (UTF-16): "wmic BaseBoard get SerialNumber"
// ===========================================================================
//
// Returns 0 on every path in the original (the int return is a thiscall-style
// artifact); callers (function_1800ce360) busy-loop + Sleep until it succeeds.
int run_wmic_get_baseboard_serial(char* out, int out_capacity)
{
    // Command line is built on the stack from movaps immediates in the binary.
    wchar_t commandLine[] = L"wmic BaseBoard get SerialNumber";

    // Output read buffer (original reserves 0x2711 = 10001 bytes).
    char readBuffer[0x2711];
    std::memset(readBuffer, 0, sizeof(readBuffer));

    HANDLE hReadPipe  = nullptr;
    HANDLE hWritePipe = nullptr;

    SECURITY_ATTRIBUTES sa = {};
    sa.nLength              = sizeof(SECURITY_ATTRIBUTES); // 24 on x64
    sa.lpSecurityDescriptor = nullptr;
    sa.bInheritHandle       = TRUE;

    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        CloseHandle(hWritePipe);
        CloseHandle(hReadPipe);
        return 0;
    }

    STARTUPINFOW si = {};
    GetStartupInfoW(&si);
    si.cb          = sizeof(STARTUPINFOW); // original sets bp value 104
    si.dwFlags     = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput  = hWritePipe;
    si.hStdError   = hWritePipe;

    PROCESS_INFORMATION pi = {};

    BOOL created = CreateProcessW(
        nullptr,
        commandLine,
        nullptr,
        nullptr,
        TRUE,            // inherit handles (pipe)
        0,
        nullptr,
        nullptr,
        &si,
        &pi);

    if (!created) {
        CloseHandle(hWritePipe);
        CloseHandle(hReadPipe);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return 0;
    }

    // Give the child up to 500ms to finish, then read whatever it produced.
    WaitForSingleObject(pi.hProcess, 500);

    DWORD bytesRead = 0;
    BOOL ok = ReadFile(hReadPipe, readBuffer, 0x2710, &bytesRead, nullptr);
    if (ok) {
        // Strip a leading "cls" token if present (orig: function_1800fb100 sscanf-style).
        // No-op equivalent: the "cls" scan was used to skip a console clear command;
        // we just proceed with the raw buffer.
        (void)0;

        // Skip the wmic column header: compare the start of the output against
        // the literal "SerialNumber" (memcmp). If it matches, advance past the
        // first newline to reach the actual value line.
        // NOTE: the literal compared in the binary is built on the stack as
        //       "SerialNumber" (see recovered_strings).
        static const char header[] = "SerialNumber";
        if (std::memcmp(readBuffer, header, std::strlen(header)) == 0) {
            // strchr(buffer, '\n')  (g178 == 10 == '\n')
            char* line = std::strchr(readBuffer, '\n');
            if (line == nullptr) {
                return 0;
            }

            // strlen of the value line; nothing to copy if empty.
            std::size_t lineLen = std::strlen(line);
            if (lineLen == 0) {
                return 0;
            }

            // Copy the value into the output buffer, dropping control / blank
            // characters. The original keeps every byte >= '!' (0x21) and, for
            // bytes < 0x21, drops only those in the mask 0x100002400, i.e.
            //   '\t'(9), '\n'(10), '\r'(13), ' '(32).  All other low bytes are
            // copied verbatim (matches the bit test 1<<(c%64) & 0x100002400).
            int outIdx = 0;
            const char* p = line;
            std::size_t remaining = lineLen;
            while (outIdx < out_capacity && remaining != 0) {
                unsigned char c = static_cast<unsigned char>(*p);
                bool isTrimmed =
                    (c < 33) &&
                    ((1ull << (c % 64)) & 0x100002400ull) != 0;
                if (!isTrimmed) {
                    out[outIdx++] = static_cast<char>(c);
                }
                ++p;
                --remaining;
            }
            // out is left without an explicit terminator here; the original
            // relies on the caller-provided buffer having been memset to 0.
        }
    }

    // The original common exit path leaks the handles on the success branch
    // (it returns before the CloseHandle block). We mirror the cleanup on the
    // failure / no-match paths only, matching the decompiled control flow.
    // (Handles closed above on the !created path.)
    return 0;
}

// ===========================================================================
// orig: function_18002e1e0 @0x18002e1e0
//
// "Open" dispatcher: converts a UTF-8 (CP_UTF8) string to UTF-16 and hands it
// to ShellExecuteW(NULL, L"open", ..., SW_SHOWDEFAULT) so the shell launches
// the associated handler. Used to open a URL or a dropped file.
//
// Original signature: function_18002e1e0(int64_t a1, int64_t a2)
//   a2 = pointer to the UTF-8 path / URL string (a1 is an unused this/ctx arg)
//
// Returns true when ShellExecuteW reports success (HINSTANCE result > 32),
// reproducing the original's `(rc - 32) ...` comparison.
// ===========================================================================
bool shell_open(const char* utf8Target)
{
    // First call sizes the conversion; CP_UTF8 == 0xfde9 == 65001.
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8Target, -1, nullptr, 0);

    wchar_t* wide = nullptr;
    if (wlen >= 1)
        wide = static_cast<wchar_t*>(std::malloc(static_cast<std::size_t>(wlen) * sizeof(wchar_t)));

    MultiByteToWideChar(CP_UTF8, 0, utf8Target, -1, wide, wlen);

    HINSTANCE rc = ShellExecuteW(nullptr, L"open", wide, nullptr, nullptr, SW_SHOWDEFAULT);

    std::free(wide);

    return reinterpret_cast<INT_PTR>(rc) > 32;
}

// ===========================================================================
// orig: function_18007d6d0 @0x18007d6d0  (command-dispatch slice only)
//
// This function is primarily an HTTP-route setup routine (cpp-httplib) and is
// otherwise out of scope for this subsystem. The two command-dispatch actions
// it performs, restored faithfully, are:
//   1. DeleteFileA("7winmm.dll")  -- removes the dropped AheadLib proxy stub.
//   2. CreateProcessA("cmd.exe /c start \"\" \"http://127.0.0.1:2904\"")
//      -- launches the default browser at the local HTTP server.
//
// The remaining route registration ("/login", "/query", "/unbind"), the
// XOR-obfuscated 82-byte stack string, and the cpp-httplib client/response
// handling are intentionally omitted (library / other subsystem).
// ===========================================================================
void launch_local_ui_and_cleanup()
{
    // 1) Delete the dropped proxy stub.
    //    Filename built on the stack from immediates:
    //    0x6e697737 "7win", 0x642e6d6d "mm.d", 0x6c6c "ll", 0x00
    DeleteFileA("7winmm.dll");

    // ... (route registration / obfuscated-string decode omitted: HTTP subsystem)

    // 2) Open the default browser at the embedded local URL.
    //    Command line assembled on the stack from movups immediates:
    //      "cmd.exe /c start" + " \"\" \"http://127." + "127.0.0.1:2904\""
    //    -> cmd.exe /c start "" "http://127.0.0.1:2904"
    char commandLine[] = "cmd.exe /c start \"\" \"http://127.0.0.1:2904\"";

    STARTUPINFOA si = {};
    si.cb = sizeof(STARTUPINFOA);
    PROCESS_INFORMATION pi = {};

    if (CreateProcessA(nullptr, commandLine, nullptr, nullptr,
                       FALSE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}
