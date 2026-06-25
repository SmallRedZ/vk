// runtime_helpers.cpp
// Stubs / implementations for the custom helper functions declared as extern
// in http_client.cpp that are not part of the CRT/STL/third-party library set.
//
// orig:
//   function_1800f4ee0  -> allocBuffer  (heap alloc for variable-length recv frames)
//   function_1800edc10  -> freeBuffer   (corresponding free)
//   function_1800d35e0  -> randRange    (bounded RNG)
//   function_1800f82dc  -> parseHexByte (strtol-style single hex byte parse)
//   function_1800ce980  -> onConnected  (signal worker thread after socket connect)
//   function_1800d0100  -> obfuscateInto (XOR obfuscation of a buffer into a dst)

#include <windows.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>

// ---------------------------------------------------------------------------
// orig: function_1800f4ee0  allocBuffer
// Allocates at least `count` bytes on the heap; returns base pointer as int64.
// The second argument is a hint (ignored here); the allocator is HeapAlloc-style.
// ---------------------------------------------------------------------------
std::int64_t allocBuffer(std::int64_t count, std::int64_t /*hint*/,
                         std::int64_t, std::int64_t)
{
    if (count <= 0) return 0;
    void* p = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                        static_cast<SIZE_T>(count));
    return reinterpret_cast<std::int64_t>(p);
}

// ---------------------------------------------------------------------------
// orig: function_1800edc10  freeBuffer
// ---------------------------------------------------------------------------
std::int64_t freeBuffer(std::int64_t obj, std::int64_t, std::int64_t, std::int64_t)
{
    if (obj) HeapFree(GetProcessHeap(), 0, reinterpret_cast<void*>(obj));
    return 0;
}

// ---------------------------------------------------------------------------
// orig: function_1800d35e0  randRange
// Returns a random integer in [lo, hi).  Uses the CRT rand() seeded by time.
// ---------------------------------------------------------------------------
static bool s_randSeeded = false;
std::int32_t randRange(std::int64_t lo, std::int64_t hi)
{
    if (!s_randSeeded) { srand(static_cast<unsigned>(GetTickCount())); s_randSeeded = true; }
    if (hi <= lo) return static_cast<std::int32_t>(lo);
    return static_cast<std::int32_t>(lo + (rand() % (hi - lo)));
}

// ---------------------------------------------------------------------------
// orig: function_1800f82dc  parseHexByte
// Parses one hex byte from *(char**)endptr, advances *endptr by 2, returns value.
// Matches the strtol(ptr, &end, 16) pattern used in clientBootstrap.
// ---------------------------------------------------------------------------
std::int64_t parseHexByte(std::int64_t /*scratch*/, char** endptr, int base,
                          std::int64_t s)
{
    if (!s) return 0;
    const char* p = reinterpret_cast<const char*>(s);
    char* e = nullptr;
    long v = strtol(p, &e, base);
    if (endptr && e) *endptr = e;
    return static_cast<std::int64_t>(v);
}

// ---------------------------------------------------------------------------
// orig: function_1800ce980  onConnected
// Signals a worker thread / event after a successful socket connection.
// The exact signal target is a CRITICAL_SECTION guard + event; stub fires a
// generic SetEvent on the g_sharedEvent handle as a best-effort approximation.
// ---------------------------------------------------------------------------
extern HANDLE g_sharedEvent;   // from overlay_d3d_imgui.cpp
void onConnected(std::int64_t /*a*/, std::int64_t /*b*/)
{
    if (g_sharedEvent) SetEvent(g_sharedEvent);
}

// ---------------------------------------------------------------------------
// orig: function_1800d0100  obfuscateInto
// XOR-obfuscates `len` bytes from the source implied by `builder` into *dst,
// using g_obfKey as the single-byte XOR key.
// ---------------------------------------------------------------------------
extern std::uint8_t g_obfKey;
std::int64_t obfuscateInto(std::int64_t* dst, std::int64_t builder, std::int64_t len)
{
    if (!dst || len <= 0) return 0;
    const char* src = reinterpret_cast<const char*>(builder);
    char*       out = reinterpret_cast<char*>(dst);
    for (std::int64_t i = 0; i < len; ++i)
        out[i] = src ? static_cast<char>(src[i] ^ g_obfKey) : 0;
    return reinterpret_cast<std::int64_t>(dst);
}

// ---------------------------------------------------------------------------
// knownMemcpy / knownMemset — extern "C" wrappers declared in http_client.cpp
// and called from sendFrame / recvFrame. Thin delegates to CRT.
// ---------------------------------------------------------------------------
extern "C" {
void* knownMemcpy(void* dst, const void* src, size_t n) { return memcpy(dst, src, n); }
void* knownMemset(void* dst, int val, size_t n)         { return memset(dst, val, n); }
// Declared but not called in the recovered bodies; provide to satisfy the linker.
void  knownFree(void* p)       { if (p) HeapFree(GetProcessHeap(), 0, p); }
void* knownAlloc(size_t n)     { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
size_t knownStrlen(const char* s) { return s ? strlen(s) : 0; }
}
