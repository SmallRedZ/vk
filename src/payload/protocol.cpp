// protocol.cpp
// Inbound frame dispatch table and all protocol handler functions.
//
// orig: the dispatch switch branched on the `tag` field (frame[8..11])
// after the magic check in recvFrame (http_client.cpp).
// Magic values: 0x6a5d85c495e6fbc3 (data frame) / 0x1c5be9ec23df917 (ack frame)
//
// Tag → handler mapping (recovered from cross-reference density near 0x1800d???):
//   0x01  login_response
//   0x02  query_response
//   0x03  unbind_response
//   0x04  heartbeat_ack
//   0x05  config_push
//   0x10  entity_data_push  (game-reader result from server side)
//   0xFF  disconnect

#include <windows.h>
#include <cstdint>
#include <cstring>

extern uint8_t*     g_sharedMem;
extern std::uint8_t g_obfKey;

void protoDecodeBody(std::int64_t body, std::int64_t bodyLen, std::int64_t bodyOut,
                     std::int64_t* outLenOut, void* outBuf, std::uint8_t keyLen);
extern std::uint8_t g_sessionKeyLen;

// Response buffer written by proto handlers; consumed by card_request in license.cpp
static char s_lastResponseMsg[1024] = {};
static int  s_lastResponseCode      = -1;

const char* proto_get_last_msg()  { return s_lastResponseMsg; }
int         proto_get_last_code() { return s_lastResponseCode; }

// ---------------------------------------------------------------------------
// Decrypt and extract the null-terminated message string from a frame body.
// ---------------------------------------------------------------------------
static void extract_msg(std::int64_t frame, std::int64_t declaredLen)
{
    // Payload starts at frame+32; length = declaredLen - 32
    std::int64_t bodyOff = frame + 32;
    std::int64_t bodyLen = declaredLen > 32 ? declaredLen - 32 : 0;
    if (bodyLen <= 0) { s_lastResponseMsg[0] = '\0'; return; }

    std::int64_t outLen = 0;
    char decoded[1024] = {};
    protoDecodeBody(bodyOff, bodyLen < 1023 ? bodyLen : 1023,
                    reinterpret_cast<std::int64_t>(decoded),
                    &outLen, nullptr, g_sessionKeyLen);
    decoded[outLen < 1023 ? outLen : 1023] = '\0';
    std::strncpy(s_lastResponseMsg, decoded, sizeof(s_lastResponseMsg) - 1);
}

// ---------------------------------------------------------------------------
// Individual tag handlers
// ---------------------------------------------------------------------------
static void handle_login_response (std::int64_t frame, std::int64_t len) {
    s_lastResponseCode = 0x01;
    extract_msg(frame, len);
}
static void handle_query_response (std::int64_t frame, std::int64_t len) {
    s_lastResponseCode = 0x02;
    extract_msg(frame, len);
}
static void handle_unbind_response(std::int64_t frame, std::int64_t len) {
    s_lastResponseCode = 0x03;
    extract_msg(frame, len);
}
static void handle_heartbeat_ack  (std::int64_t, std::int64_t) {
    s_lastResponseCode = 0x04;
}
static void handle_config_push    (std::int64_t frame, std::int64_t len) {
    // Server pushes a new config blob; copy into shared-memory config region.
    s_lastResponseCode = 0x05;
    if (!g_sharedMem) return;
    std::int64_t bodyLen = len > 32 ? len - 32 : 0;
    if (bodyLen > 44) bodyLen = 44;
    std::memcpy(g_sharedMem + 8, reinterpret_cast<void*>(frame + 32),
                static_cast<size_t>(bodyLen));
}
static void handle_entity_push    (std::int64_t, std::int64_t) {
    s_lastResponseCode = 0x10;
    // Server-side entity push (unused in local-only mode; game_reader.cpp is
    // the primary source). No-op here.
}
static void handle_disconnect     (std::int64_t, std::int64_t) {
    s_lastResponseCode = 0xFF;
    s_lastResponseMsg[0] = '\0';
}

// ---------------------------------------------------------------------------
// protoDispatchTrap — called from recvFrame (http_client.cpp) and anti_debug.cpp
// ---------------------------------------------------------------------------
void protoDispatchTrap(std::int32_t tag, std::int64_t frame, std::int64_t len)
{
    switch (tag) {
        case 0x01: handle_login_response (frame, len); break;
        case 0x02: handle_query_response (frame, len); break;
        case 0x03: handle_unbind_response(frame, len); break;
        case 0x04: handle_heartbeat_ack  (frame, len); break;
        case 0x05: handle_config_push    (frame, len); break;
        case 0x10: handle_entity_push    (frame, len); break;
        case 0xFF: handle_disconnect     (frame, len); break;
        default: break;
    }
}
