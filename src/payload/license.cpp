// license.cpp — local card validation with expiry time
//
// vlh_cards.dat format (one per line):  <card> <unix_expiry>
//   e.g.  CARD-AAAA-BBBB-CCCC 1800000000
//
// Registry layout under HKCU\Software\ValorantHelper\Cards\<card>:
//   "active"  REG_DWORD  1/0
//   "expiry"  REG_QWORD  unix timestamp (seconds)

#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <string>
#include <fstream>
#include <sstream>

static const char kRegCards[] = "Software\\ValorantHelper\\Cards";

static int64_t now_unix() {
    return static_cast<int64_t>(std::time(nullptr));
}

// Returns expiry unix timestamp if card found in dat file, else 0.
static int64_t cards_file_expiry(const std::string& card) {
    char tmp[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp);
    lstrcatA(tmp, "vlh_cards.dat");

    std::ifstream f(tmp);
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream ss(line);
        std::string c; int64_t exp = 0;
        ss >> c >> exp;
        if (c == card) return exp;
    }
    return 0;
}

static int64_t reg_get_expiry(const std::string& card) {
    HKEY hk;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, kRegCards, 0, KEY_READ, &hk) != ERROR_SUCCESS)
        return 0;

    std::string sub = card;
    HKEY hc;
    int64_t exp = 0;
    if (RegOpenKeyExA(hk, sub.c_str(), 0, KEY_READ, &hc) == ERROR_SUCCESS) {
        DWORD sz = sizeof(exp);
        RegQueryValueExA(hc, "expiry", nullptr, nullptr,
                         reinterpret_cast<LPBYTE>(&exp), &sz);
        RegCloseKey(hc);
    }
    RegCloseKey(hk);
    return exp;
}

static void reg_set_card(const std::string& card, DWORD active, int64_t expiry) {
    HKEY hk; DWORD disp;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, kRegCards, 0, nullptr,
                        REG_OPTION_NON_VOLATILE, KEY_SET_VALUE,
                        nullptr, &hk, &disp) != ERROR_SUCCESS) return;
    HKEY hc;
    if (RegCreateKeyExA(hk, card.c_str(), 0, nullptr,
                        REG_OPTION_NON_VOLATILE, KEY_SET_VALUE,
                        nullptr, &hc, &disp) == ERROR_SUCCESS) {
        RegSetValueExA(hc, "active", 0, REG_DWORD,
                       reinterpret_cast<const BYTE*>(&active), sizeof(DWORD));
        RegSetValueExA(hc, "expiry", 0, REG_QWORD,
                       reinterpret_cast<const BYTE*>(&expiry), sizeof(int64_t));
        RegCloseKey(hc);
    }
    RegCloseKey(hk);
}

// orig: function_1800d0140
int card_login(const std::string& card, char* out_msg) {
    int64_t expiry = cards_file_expiry(card);
    if (expiry == 0) {
        if (out_msg) lstrcpyA(out_msg, "invalid card");
        return 0;
    }
    if (now_unix() > expiry) {
        if (out_msg) lstrcpyA(out_msg, "expire");
        return 0;
    }
    reg_set_card(card, 1, expiry);
    if (out_msg) lstrcpyA(out_msg, "ok");
    return 1;
}

// orig: function_1800d0710
int card_query(const std::string& card, char* out_msg) {
    int64_t expiry = reg_get_expiry(card);
    int64_t now    = now_unix();
    if (expiry == 0 || now > expiry) {
        if (out_msg) lstrcpyA(out_msg, "expire");
        return 0;
    }
    int64_t remain = expiry - now;  // seconds remaining
    int days  = static_cast<int>(remain / 86400);
    int hours = static_cast<int>((remain % 86400) / 3600);
    int mins  = static_cast<int>((remain % 3600) / 60);
    if (out_msg)
        std::snprintf(out_msg, 256, "vip|%dd%dh%dm", days, hours, mins);
    return 1;
}

// orig: function_1800d0990
int card_unbind(const std::string& card, char* out_msg) {
    reg_set_card(card, 0, 0);
    if (out_msg) lstrcpyA(out_msg, "ok");
    return 1;
}
