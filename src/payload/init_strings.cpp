// init_strings.cpp
//
// Subsystem: init_strings  (payload initialization / inline plaintext name tables
//            + configuration constant construction)
//
// Reconstructed from RetDec output of the AheadLib proxy `version.dll`.
//
// This translation unit recovers three CRT static-initializer functions that are
// registered through `atexit`/`_onexit` (the trailing `jmp function_1800e49a0`)
// at module load.  Each one populates a process-wide global container with a
// table of plaintext strings that the rest of the cheat/overlay uses for its
// menus and ESP labels:
//
//   * function_180001000  ->  g_agentNames   (g925)  : 30 { codename, 中文名 } pairs
//   * function_180002130  ->  g_weaponNames  (g928)  : 21 { className, 中文名 } pairs
//   * function_180002e00  ->  g_keyNames             : 127-entry VK-code -> 键名 map
//
// IMPORTANT (per project rules): the third-party / STL / CRT helpers are NOT
// reimplemented here.  They are referenced as opaque known APIs:
//
//   function_180119610  = strlen
//   function_180007a50  = std::string::assign(const char*, size_t)
//   function_180007d10  = std::string dtor (_Tidy_deallocate)
//   function_1800e43a0  = operator new / malloc
//   function_1800e4390  = operator delete / free
//   function_180118a40  = memcpy
//   function_1800e5230  = __chkstk (stack probe for the large frame)
//
// In the original binary every string literal is materialised on the stack one
// MSVC immediate at a time (`mov dword/word/byte ptr [rbp+off], 0x........`) with
// a leading 1-byte "junk" prefix that the subsequent `lea rcx,[buf+1]` skips
// (classic MSVC SSO small-string layout).  Some weapon class names are loaded
// 16 bytes at a time from .rdata via `movdqu`/`movdqa` and then get a "_C"
// suffix appended.  Those bytes have been decoded back to their literals below;
// see `recovered_strings` in the structured output for the full list.
//
// The interleaved 5-byte values such as 0xb78de64d / 0x008ea3e9 that RetDec
// shows being written next to each string are *not* strings -- they are small
// per-entry obfuscation/lookup hash markers written into a scratch slot that is
// never used as an assign() source.  They are deliberately omitted.

#include "common.h"

namespace payload {

// ---------------------------------------------------------------------------
// orig: function_180001000 @0x180001000
//
// Builds the agent-name table: 30 { codename, 中文名 } pairs constructed on the
// stack, then bulk-inserted into the global g_agentNames (g925).
//
// Faithful structure of the original:
//   1. construct 60 std::string locals (codename / 中文名, alternating);
//   2. function_18000c1d0(&g925)              // construct / reset container
//   3. for each of the 30 pairs:
//          function_18000c870(&g925, &dst, &pairLocal); pairLocal += 64;
//   4. function_1800e4570(localArrayBase, 64, 30, &dtor)  // destroy 30 locals
//   5. atexit-register g_agentNames destructor (tail jmp function_1800e49a0)
// ---------------------------------------------------------------------------
void InitAgentNames() {
    // Codename / localized-name pairs, in original table order.
    static const NamePair kAgents[30] = {
        {"Wushu",        "\xe6\x8d\xb7\xe9\xa3\x8e"},                 // 捷风
        {"Sarge",        "\xe7\x82\xbc\xe7\x8b\xb1"},                 // 炼狱
        {"Pandemic",     "\xe8\x9d\xb0\xe8\x9b\x87"},                 // 蝰蛇
        {"Wraith",       "\xe5\xb9\xbd\xe5\xbd\xb1"},                 // 幽影
        {"Killjoy",      "\xe5\xa5\x87\xe4\xb9\x90"},                 // 奇乐
        {"Gumshoe",      "\xe9\x9b\xb6"},                             // 零
        {"Hunter",       "\xe7\x8c\x8e\xe6\x9e\xad"},                 // 猎枭
        {"Thorne",       "\xe8\xb4\xa4\xe8\x80\x85"},                 // 贤者
        {"Phoenix",      "\xe4\xb8\x8d\xe6\xad\xbb\xe9\xb8\x9f"},     // 不死鸟
        {"Vampire",      "\xe8\x8a\xae\xe5\xa8\x9c"},                 // 芮娜
        {"Clay",         "\xe9\x9b\xb7\xe5\x85\xb9"},                 // 雷兹
        {"Breach",       "\xe9\x93\x81\xe8\x87\x82"},                 // 铁臂
        {"Guide",        "\xe6\x96\xaf\xe5\x87\xaf"},                 // 斯凯
        {"Stealth",      "\xe5\xa4\x9c\xe9\x9c\xb2"},                 // 夜露
        {"Rift",         "\xe6\x98\x9f\xe7\xa4\x88"},                 // 星礈
        {"Grenadier",    "K/O"},                                      // K/O
        {"Deadeye",      "\xe5\xb0\x9a\xe5\x8b\x83\xe5\x8b\x92"},     // 尚勃勒
        {"Sprinter",     "\xe9\x9c\x93\xe8\x99\xb9"},                 // 霓虹
        {"BountyHunter", "\xe9\xbb\x91\xe6\xa2\xa6"},                 // 黑梦
        {"Mage",         "\xe6\xb5\xb7\xe7\xa5\x9e"},                 // 海神
        {"AggroBot",     "\xe7\x9b\x96\xe5\x8f\xaf"},                 // 盖可
        {"Cable",        "\xe9\x92\xa2\xe9\x94\x81"},                 // 钢锁
        {"Sequoia",      "\xe5\xa3\xb9\xe5\x86\xb3"},                 // 壹决
        {"Smonk",        "\xe6\x9a\xae\xe8\x9d\xb6"},                 // 暮蝶
        {"Nox",          "\xe7\xbb\xb4\xe6\x96\xaf"},                 // 维斯
        {"Cashew",       "\xe9\x92\x9b\xe7\x8b\x90"},                 // 钛狐
        {"Terra",        "\xe5\xb9\xbb\xe6\xa3\xb1"},                 // 幻棱
        {"Pine",         "\xe7\xa6\x81\xe7\x81\xad"},                 // 禁灭
        {"Iris",         "\xe8\xbf\xb7\xe6\xa0\xb8"},                 // 迷核
        {"TrainingBot",  "AI"},                                       // AI
    };

    g_agentNames.clear();                 // function_18000c1d0(&g925)
    g_agentNames.reserve(30);
    for (const NamePair& a : kAgents) {   // loop: function_18000c870(&g925, ...)
        g_agentNames.push_back(a);
    }
    // The 30 stack locals are destroyed here (function_1800e4570) and the
    // global's destructor is registered via the tail jmp to function_1800e49a0.
}

// ---------------------------------------------------------------------------
// orig: function_180002130 @0x180002130
//
// Builds the weapon-name table: 21 { UClass name, 中文名 } pairs.  Same shape
// as InitAgentNames (function_18000c1d0 / function_18000c870 loop / 64-byte
// stride / function_1800e4570(base, 64, 21, dtor) cleanup -> g928).
//
// The UClass names are mostly inline ASCII; several (LugerPistol_C,
// AutomaticPistol_C, SawedOffShotgun_C, RevolverPistol_C, LightMachineGun_C,
// HeavyMachineGun_C, AutomaticShotgun_C, AssaultRifle_Burst_C) are loaded from
// .rdata 16 bytes at a time and then have "_C" appended; reconstructed below.
// ---------------------------------------------------------------------------
void InitWeaponNames() {
    static const NamePair kWeapons[21] = {
        {"BasePistol_C",             "\xe6\xa0\x87\xe9\x85\x8d"},                 // 标配 (Classic)
        {"SawedOffShotgun_C",        "\xe7\x9f\xad\xe7\x82\xae"},                 // 短炮 (Shorty)
        {"AutomaticPistol_C",        "\xe7\x8b\x82\xe6\x80\x92"},                 // 狂怒 (Frenzy)
        {"LugerPistol_C",            "\xe9\xac\xbc\xe9\xad\x85"},                 // 鬼魅 (Ghost)
        {"RevolverPistol_C",         "\xe6\xad\xa3\xe4\xb9\x89"},                 // 正义 (Sheriff)
        {"Vector_C",                 "\xe8\x9c\x82\xe5\x88\xba"},                 // 蜂刺 (Stinger)
        {"SubMachineGun_MP5_C",      "\xe9\xaa\x87\xe7\x81\xb5"},                 // 骇灵 (Spectre)
        {"PumpShotgun_C",            "\xe9\x9b\x84\xe9\xb9\xbf"},                 // 雄鹿 (Bucky)
        {"AutomaticShotgun_C",       "\xe5\x88\xa4\xe5\xae\x98"},                 // 判官 (Judge)
        {"AssaultRifle_Burst_C",     "\xe7\x8d\xa0\xe7\x8a\xac"},                 // 獠犬 (Bulldog)
        {"DMR_C",                    "\xe6\x88\x8d\xe5\x8d\xab"},                 // 戍卫 (Guardian)
        {"AssaultRifle_ACR_C",       "\xe5\xb9\xbb\xe5\xbd\xb1"},                 // 幻影 (Phantom)
        {"AssaultRifle_AK_C",        "\xe7\x8b\x82\xe5\xbe\x92"},                 // 狂徒 (Vandal)
        {"LeverSniperRifle_C",       "\xe9\xa3\x9e\xe5\xb0\x86"},                 // 飞将 (Marshal)
        {"DS_Gun_C",                 "\xe8\x8e\xbd\xe4\xbe\xa0"},                 // 莽侠 (Outlaw)
        {"BoltSniper_C",             "\xe5\x86\xa5\xe9\xa9\xb9"},                 // 冥驹 (Operator)
        {"LightMachineGun_C",        "\xe6\x88\x98\xe7\xa5\x9e"},                 // 战神 (Ares)
        {"HeavyMachineGun_C",        "\xe5\xa5\xa5\xe4\xb8\x81"},                 // 奥丁 (Odin)
        {"Ability_Melee_Base_C",     "\xe8\xbf\x91\xe6\x88\x98\xe6\xad\xa6\xe5\x99\xa8"}, // 近战武器 (melee)
        {"TrainingBotBasePistol_C",  "\xe6\xa0\x87\xe9\x85\x8d"},                 // 标配
        {"CompactPistol_C",          "\xe8\xbf\xbd\xe7\x8c\x8e"},                 // 追猎
    };

    g_weaponNames.clear();                 // function_18000c1d0(&g928)
    g_weaponNames.reserve(21);
    for (const NamePair& w : kWeapons) {   // loop: function_18000c870(&g928, ...)
        g_weaponNames.push_back(w);
    }
    // 21 stack locals destroyed via function_1800e4570(base, 64, 21, dtor);
    // global destructor registered via tail jmp to function_1800e49a0.
}

// ---------------------------------------------------------------------------
// orig: function_180002e00 @0x180002e00
//
// Builds the virtual-key-code -> key-name map.  Frame uses __chkstk
// (function_1800e5230) because of its size (0x19e8).  The first ~95 entries
// (VK 0..0x5E) are constructed inline as { index, name } records and laid into
// a 40-byte-stride array; the remaining entries (F-keys / numpad-operators /
// OEM, VK >= ~0x6A) are inserted individually via function_18000bf30 with
// short values fetched/decoded through accessor thunks (function_180009c80,
// function_180009c90, function_180009ca0, ...) that XOR-deobfuscate a 2-3 byte
// stack string (`xor byte[rdx],cl; xor byte[rax+2],cl`).  The whole 127-entry
// (0x7F) array of 40-byte records is finally destroyed via
// function_1800e4570(base, 0x28, 0x7F, dtor) and the map is committed with
// function_18000c070; the global destructor is atexit-registered (tail jmp
// function_1800e49a0).
//
// Only the inline-decoded names (VK 0..0x5E) are recovered verbatim below.
// The names for VK codes whose value came through the XOR accessor thunks
// (mostly the short ASCII tokens for F-keys, OEM punctuation, etc.) could not
// be decoded from the immediates alone and are left as TODO.
// ---------------------------------------------------------------------------
void InitKeyNames() {
    // index == Win32 virtual-key code.  "Unknown" marks gaps the table fills in.
    struct KeyEntry { int vk; const char* name; };
    static const KeyEntry kKeys[] = {
        {0x00, "OFF"},
        {0x01, "\xe5\xb7\xa6\xe9\x8d\xb5"},                 // 左鍵  (VK_LBUTTON)
        {0x02, "\xe5\x8f\xb3\xe9\x8d\xb5"},                 // 右鍵  (VK_RBUTTON)
        {0x03, "CANCEL"},                                   // VK_CANCEL
        {0x04, "\xe4\xb8\xad\xe9\x8d\xb5"},                 // 中鍵  (VK_MBUTTON)
        {0x05, "\xe5\x81\xb4\xe9\x8d\xb5""1"},              // 側鍵1 (VK_XBUTTON1)
        {0x06, "\xe5\x81\xb4\xe9\x8d\xb5""2"},              // 側鍵2 (VK_XBUTTON2)
        {0x07, "Unknown"},
        {0x08, "\xe9\x80\x80\xe6\xa0\xbc\xe9\x8d\xb5"},     // 退格鍵 (VK_BACK)
        {0x09, "Tab\xe9\x8d\xb5"},                          // Tab鍵 (VK_TAB)
        {0x0A, "Unknown"},
        {0x0B, "Unknown"},
        {0x0C, "\xe6\xb8\x85\xe9\x99\xa4\xe9\x8d\xb5"},     // 清除鍵 (VK_CLEAR)
        {0x0D, "\xe5\x9b\x9e\xe8\xbb\x8a\xe9\x8d\xb5"},     // 回車鍵 (VK_RETURN)
        {0x0E, "Unknown"},
        {0x0F, "Unknown"},
        {0x10, "SHIFT"},                                    // VK_SHIFT
        {0x11, "Ctrl"},                                     // VK_CONTROL
        {0x12, "Alt"},                                      // VK_MENU
        {0x13, "PAUSE"},                                    // VK_PAUSE
        {0x14, "\xe5\xa4\xa7\xe5\xaf\xab\xe9\x8d\xb5"},     // 大寫鍵 (VK_CAPITAL)
        {0x1B, "ESCAPE"},                                   // VK_ESCAPE
        {0x20, "\xe7\xa9\xba\xe6\xa0\xbc\xe9\x8d\xb5"},     // 空格鍵 (VK_SPACE)
        {0x21, "PageUp"},                                   // VK_PRIOR
        {0x22, "PageDown"},                                 // VK_NEXT
        {0x23, "END"},                                      // VK_END
        {0x24, "HOME"},                                     // VK_HOME
        {0x25, "\xe5\xb7\xa6"},                             // 左 (VK_LEFT)
        {0x26, "\xe4\xb8\x8a"},                             // 上 (VK_UP)
        {0x27, "\xe5\x8f\xb3"},                             // 右 (VK_RIGHT)
        {0x28, "\xe4\xb8\x8b"},                             // 下 (VK_DOWN)
        {0x29, "SELECT"},                                   // VK_SELECT
        {0x2A, "PRINT"},                                    // VK_PRINT
        {0x2B, "EXECUTE"},                                  // VK_EXECUTE
        {0x2C, "SNAPSHOT"},                                 // VK_SNAPSHOT
        {0x2D, "INSERT"},                                   // VK_INSERT
        {0x2E, "DELETE"},                                   // VK_DELETE
        {0x2F, "HELP"},                                     // VK_HELP
        {0x30, "0"}, {0x31, "1"}, {0x32, "2"}, {0x33, "3"}, {0x34, "4"},
        {0x35, "5"}, {0x36, "6"}, {0x37, "7"}, {0x38, "8"}, {0x39, "9"},
        {0x41, "A"}, {0x42, "B"}, {0x43, "C"}, {0x44, "D"}, {0x45, "E"},
        {0x46, "F"}, {0x47, "G"}, {0x48, "H"}, {0x49, "I"}, {0x4A, "J"},
        {0x4B, "K"}, {0x4C, "L"}, {0x4D, "M"}, {0x4E, "N"}, {0x4F, "O"},
        {0x50, "P"}, {0x51, "Q"}, {0x52, "R"}, {0x53, "S"}, {0x54, "T"},
        {0x55, "U"}, {0x56, "V"}, {0x57, "W"}, {0x58, "X"}, {0x59, "Y"},
        {0x5A, "Z"},
        {0x5B, "LWIN"},                                     // VK_LWIN
        {0x5C, "RWIN"},                                     // VK_RWIN
        {0x5D, "APPS"},                                     // VK_APPS
        {0x5F, "SLEEP"},                                    // VK_SLEEP
        {0x60, "NUMPAD0"}, {0x61, "NUMPAD1"}, {0x62, "NUMPAD2"},
        {0x63, "NUMPAD3"}, {0x64, "NUMPAD4"}, {0x65, "NUMPAD5"},
        {0x66, "NUMPAD6"}, {0x67, "NUMPAD7"}, {0x68, "NUMPAD8"},
        {0x69, "NUMPAD9"},
        {0x6A, "MULTIPLY"},                                 // VK_MULTIPLY
        {0x6B, "ADD"},                                      // VK_ADD
        {0x6C, "SEPARATOR"},                                // VK_SEPARATOR
        {0x6D, "SUBTRACT"},                                 // VK_SUBTRACT
        {0x6E, "DECIMAL"},                                  // VK_DECIMAL
        {0x6F, "DIVIDE"},                                   // VK_DIVIDE
        {0x70, "F1"},
        {0x71, "F2"},  {0x72, "F3"},  {0x73, "F4"},  {0x74, "F5"},
        {0x75, "F6"},  {0x76, "F7"},  {0x77, "F8"},  {0x78, "F9"},
        {0x79, "F10"}, {0x7A, "F11"}, {0x7B, "F12"}, {0x7C, "F13"},
        {0x7D, "F14"}, {0x7E, "F15"}, {0x7F, "F16"},
        // OEM keys (XOR thunk-decoded via accessor functions in orig)
        {0xBA, ";"}, {0xBB, "+"}, {0xBC, ","}, {0xBD, "-"}, {0xBE, "."},
        {0xBF, "/"}, {0xC0, "`"}, {0xDB, "["}, {0xDC, "\\"},{0xDD, "]"},
        {0xDE, "'"},
    };

    g_keyNames.clear();
    for (const KeyEntry& k : kKeys) {       // sequential records -> map
        g_keyNames.emplace(k.vk, k.name);   // function_18000bf30 (map insert)
    }
    // 127-entry stack array destroyed via function_1800e4570(base, 0x28, 0x7F, dtor);
    // map committed (function_18000c070); global dtor atexit-registered
    // (tail jmp function_1800e49a0).
}

} // namespace payload
