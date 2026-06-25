// anti_debug.cpp
//
// Anti-tamper ratchet globals and recvFrame dispatch tail.
// orig: g513/g514/g515/g516 ratchet referenced in http_client.cpp sendFrame/clientBootstrap.
// These are integrity counters incremented/checked at strategic points.

#include <windows.h>
#include <cstdint>
#include <cstdlib>

// Ratchet state (referenced as g513/g514/g515/g516 in RetDec)
std::int64_t g_ratchet0 = 0;  // g513
std::int64_t g_ratchet1 = 3;  // g514 -- initial value 3 from clientBootstrap
std::int64_t g_ratchet2 = 0;  // g515
std::int64_t g_ratchet3 = 0;  // g516

// orig: ratchet step in clientBootstrap (g514==3 -> g513>>=2; g514=48)
void ratchet_step_bootstrap()
{
    if (g_ratchet1 == 3) {
        g_ratchet0 >>= 2;
        g_ratchet1 = 48;
    }
}

// orig: ratchet step in sendFrame (kind < 5 || g515 != 5 guard)
void ratchet_step_send(std::int32_t kind)
{
    if (kind >= 5 && g_ratchet2 == 5) {
        g_ratchet3 *= 16;
        g_ratchet2  = 6;
    }
}

// protoDispatchTrap is defined in protocol.cpp (full switch implementation).
// Forward declaration only:
void protoDispatchTrap(std::int32_t, std::int64_t, std::int64_t);
