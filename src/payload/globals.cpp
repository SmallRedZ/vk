// globals.cpp — single-definition point for all shared payload globals.
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <map>
#include <vector>
#include "common.h"

// g561 — security cookie at global scope (matches http_client.cpp extern)
std::uint64_t g_securityCookie = 0;
std::uint64_t securityCookieEpilogue(std::uint64_t v) { return v; }

namespace payload {
    std::vector<NamePair>      g_agentNames;
    std::vector<NamePair>      g_weaponNames;
    std::map<int, std::string> g_keyNames;
}

SOCKET           g_sock          = INVALID_SOCKET;
sockaddr_in      g_serverAddr    = {};
CRITICAL_SECTION g_sendLock      = {};
CRITICAL_SECTION g_lockB         = {};
CRITICAL_SECTION g_reconnectLock = {};
CRITICAL_SECTION g_recvLock      = {};
bool             g_csInitialized = false;
bool             g_sendStarted   = false;
std::uint8_t     g_keepReconnect = 0;
std::uint8_t     g_sessionKeyLen = 0;
std::int64_t     g_hostObfLen    = 0;
std::int64_t     g_extraObfLen   = 0;
std::int64_t     g_userObfLen    = 0;
std::uint8_t     g_hasExtra      = 0;
std::uint8_t     g_obfKey        = 0;
std::uint8_t     g_obfKey2       = 0;
std::uint8_t     g_field1090     = 0;
char             g_sessionSalt[200] = {};
char             g_perByteKey[64]   = {};
