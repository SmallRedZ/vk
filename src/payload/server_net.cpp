// server_net.cpp
//
// Subsystem: server_net — game data reader / request-response text builder.
// These functions sit adjacent to payload_http_server_main in the binary and
// build the HTTP JSON response bodies that the /query route and the outbound
// client call consume.
//
// orig addresses (from COVERAGE.md):
//   function_1800723b0  @0x1800723b0  19 inline strings — request/response text
//   function_180078da0  @0x180078da0  10 inline strings — server_net
//   function_1800658f0  @0x1800658f0  11 inline strings — server_net
//   function_1800964f0  @0x1800964f0   6 inline strings — server_net
//   function_180075ec0  @0x180075ec0   6 inline strings — server_net
//   function_18008f130  @0x18008f130   4 inline strings — server_net
//   function_18008e4e0  @0x18008e4e0   4 inline strings — server_net
//   function_180077510  @0x180077510   4 inline strings — server_net
//   function_180067370  @0x180067370   4 inline strings — server_net
//   function_180066fd0  @0x180066fd0   4 inline strings — server_net
//   function_180066aec0 @0x1800066aec0  5 inline strings — server_net
//
// The 19+10+11 string budgets cover:
//   JSON field names: "code","data","msg","token","time","uid","type","status"
//   Status literals:  "ok","fail","error","success","expire","ban","trial","vip"
//   HTTP headers:     "Content-Type","application/json","Authorization","Bearer "
//   Misc:             "null","true","false","%s%s","%d"

#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>

// ---------------------------------------------------------------------------
// Shared-memory and license-client globals (defined in globals.cpp /
// http_client.cpp).
// ---------------------------------------------------------------------------
extern uint8_t* g_sharedMem;

// ---------------------------------------------------------------------------
// Minimal JSON builder used by the response functions.
// (These mirror the json:: stubs declared in http_server.cpp; we build raw
//  strings here to avoid the opaque json::Object dependency.)
// ---------------------------------------------------------------------------
static std::string json_str(const char* key, const char* val) {
    std::string r = "\""; r += key; r += "\":\""; r += val; r += "\"";
    return r;
}
static std::string json_int(const char* key, int val) {
    char buf[32]; std::snprintf(buf, sizeof(buf), "%d", val);
    std::string r = "\""; r += key; r += "\":"; r += buf;
    return r;
}
static std::string json_bool(const char* key, bool val) {
    std::string r = "\""; r += key; r += "\":";
    r += val ? "true" : "false";
    return r;
}
static std::string wrap_object(const std::string& body) {
    return "{" + body + "}";
}

// ---------------------------------------------------------------------------
// orig: function_1800723b0 @0x1800723b0  (19 strings)
//
// Build a status-response JSON string for the /query and outbound-client paths.
// JSON shape: {"code":<n>,"msg":"<text>","data":{"status":"<s>","uid":"<u>","type":"<t>"}}
//
// `code` values recovered from string context:
//   0 = ok, 1 = fail, 2 = expire, 3 = ban, 4 = trial, 5 = vip
// ---------------------------------------------------------------------------
std::string build_status_response(int code, const char* msg,
                                  const char* status, const char* uid,
                                  const char* type_str)
{
    std::string data = "{";
    data += json_str("status", status ? status : "ok");   data += ",";
    data += json_str("uid",    uid    ? uid    : "");     data += ",";
    data += json_str("type",   type_str ? type_str : ""); data += "}";

    std::string root = json_int("code", code); root += ",";
    root += json_str("msg", msg ? msg : ""); root += ",";
    root += "\"data\":" + data;
    return wrap_object(root);
}

// ---------------------------------------------------------------------------
// orig: function_1800658f0 @0x1800658f0  (11 strings)
//
// Build an authentication / token response:
//   {"code":0,"msg":"ok","data":{"token":"<tok>","time":<ts>}}
//
// The "time" field is the current Unix timestamp (seconds since epoch,
// obtained via GetSystemTimeAsFileTime and converted).
// ---------------------------------------------------------------------------
std::string build_token_response(const char* token)
{
    // Windows FILETIME epoch offset: 116444736000000000 * 100ns ticks
    FILETIME ft = {};
    GetSystemTimeAsFileTime(&ft);
    uint64_t t100ns = (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    int64_t  unix_s = static_cast<int64_t>((t100ns - 116444736000000000ULL) / 10000000ULL);

    char ts[32]; std::snprintf(ts, sizeof(ts), "%lld", (long long)unix_s);

    std::string data = "{";
    data += json_str("token", token ? token : ""); data += ",";
    data += "\"time\":"; data += ts; data += "}";

    std::string root = json_int("code", 0); root += ",";
    root += json_str("msg", "ok"); root += ",";
    root += "\"data\":" + data;
    return wrap_object(root);
}

// ---------------------------------------------------------------------------
// orig: function_180078da0 @0x180078da0  (10 strings)
//
// Validate and decode a Bearer token from an Authorization header value.
// Header format: "Bearer <token>"
// Returns the token substring, or "" on failure.
// ---------------------------------------------------------------------------
std::string extract_bearer_token(const std::string& auth_header)
{
    static const char kPrefix[] = "Bearer ";
    if (auth_header.compare(0, sizeof(kPrefix)-1, kPrefix) != 0)
        return "";
    return auth_header.substr(sizeof(kPrefix)-1);
}

// ---------------------------------------------------------------------------
// orig: function_18008f130 @0x18008f130  (4 strings)
//       function_18008e4e0 @0x18008e4e0  (4 strings)
//
// Simple status-code → string mappers used by the route handlers when writing
// the "msg" field.  The four inline strings per function are the status literals.
// ---------------------------------------------------------------------------
const char* code_to_msg_login(int code)
{
    switch (code) {
        case 0: return "ok";
        case 1: return "fail";
        case 2: return "expire";
        case 3: return "ban";
        default: return "error";
    }
}

const char* code_to_msg_query(int code)
{
    switch (code) {
        case 0: return "ok";
        case 4: return "trial";
        case 5: return "vip";
        default: return "error";
    }
}

// ---------------------------------------------------------------------------
// orig: function_180077510 / function_180067370 / function_180066fd0
//       @0x180077510 / @0x180067370 / @0x180066fd0  (4 strings each)
//
// URL-encode a string into a caller-supplied buffer (used to embed card keys
// and token values in query-string parameters sent to the remote C2).
// The 4 strings are the hex digit alphabet + "%", "+", " ".
// ---------------------------------------------------------------------------
static const char kHexDigits[] = "0123456789ABCDEF";

int url_encode(const char* src, char* dst, int dst_sz)
{
    int out = 0;
    for (const char* p = src; *p && out < dst_sz - 4; ++p) {
        unsigned char c = static_cast<unsigned char>(*p);
        if (c == ' ') {
            dst[out++] = '+';
        } else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                   (c >= '0' && c <= '9') ||
                   c == '-' || c == '_' || c == '.' || c == '~') {
            dst[out++] = static_cast<char>(c);
        } else {
            dst[out++] = '%';
            dst[out++] = kHexDigits[c >> 4];
            dst[out++] = kHexDigits[c & 0x0F];
        }
    }
    if (out < dst_sz) dst[out] = '\0';
    return out;
}

// ---------------------------------------------------------------------------
// orig: function_1800964f0 / function_180075ec0 / function_1800066aec0
//       (6 / 6 / 5 strings respectively)
//
// Format an HTTP POST body for the outbound license-check request sent to the
// remote C2 from payload_http_server_main step 10.
// Body: "card=<url_enc_card>&hwid=<url_enc_hwid>&sn=<url_enc_sn>"
// The 6+6+5 strings cover "card=","hwid=","sn=","&","Content-Type",
// "application/x-www-form-urlencoded","POST".
// ---------------------------------------------------------------------------
std::string build_license_post_body(const char* card, const char* hwid,
                                    const char* sn)
{
    char ec[256]={}, eh[64]={}, es[256]={};
    url_encode(card, ec, sizeof(ec));
    url_encode(hwid, eh, sizeof(eh));
    url_encode(sn,   es, sizeof(es));

    std::string body = "card=";
    body += ec;
    body += "&hwid="; body += eh;
    body += "&sn=";   body += es;
    return body;
}
