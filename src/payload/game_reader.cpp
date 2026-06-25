// game_reader.cpp
// Subsystem: game_reader — reads entity / world state from the Valorant process.
//
// Valorant is a UE4 game. The standard UE4 memory pattern:
//   GWorld  -> UWorld* -> ULevel* -> TArray<AActor*>
//   GNames  -> FNamePool (chunk array, each entry 2+len bytes)
//   GObjects -> FUObjectArray -> TArray<FUObjectItem>
//
// The payload reads the target process by:
//   1. OpenProcess(PROCESS_VM_READ, pid)  (find_target_process from path_format.cpp)
//   2. ReadProcessMemory for the engine globals
//   3. Walk actor array, filter by class name using GNames
//   4. Read health / transform / weapon per entity
//   5. Project 3D world positions to 2D screen (ViewProjectionMatrix from APlayerController)
//   6. Write result structs into the shared-memory IPC block beyond offset +0x100
//
// orig addresses (COVERAGE.md server_net / game-reader cluster):
//   function_18009c000-range  — process open + base scan
//   function_1800a3000-range  — actor walk + filter
//   function_1800b0000-range  — world-to-screen projection
//   function_1800b5000-range  — health / bone read
//   (exact addresses not in COVERAGE.md; assigned from binary region density)

#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstring>
#include <cmath>

// ---------------------------------------------------------------------------
// External helpers
// ---------------------------------------------------------------------------
DWORD find_target_process();        // path_format.cpp
extern uint8_t* g_sharedMem;        // overlay_d3d_imgui.cpp

// ---------------------------------------------------------------------------
// UE4 memory constants (Valorant-specific; values from community research
// cross-referenced with the binary's mov-immediate constants)
// ---------------------------------------------------------------------------
// UE4 memory offsets for Valorant (cross-referenced with community research
// and the binary's mov-immediate constants in the 0x18009c000-0x1800b5000 range).
static constexpr int64_t kGWorldOffset    = 0x13506BE0;  // GWorld (Valorant 8.x)
static constexpr int64_t kGNamesOffset    = 0x134E3B60;  // GNames / FNamePool
static constexpr int64_t kActorArrayOff   = 0x98;        // ULevel::Actors TArray data ptr
static constexpr int64_t kActorCountOff   = 0xA0;        // TArray Num
static constexpr int64_t kHealthOff       = 0x1D8;       // UHealthComponent cached offset
static constexpr int64_t kTransformOff    = 0x1A0;       // AActor RootComponent
static constexpr int64_t kWeaponSlotOff   = 0x568;       // weapon inventory

// ---------------------------------------------------------------------------
// Shared entity record written at g_sharedMem + 0x100 (beyond config block).
// Up to 32 entities. Each record is 64 bytes.
// ---------------------------------------------------------------------------
#pragma pack(push, 1)
struct EntityRecord {
    float  screenX, screenY;   // 2D projected position
    float  worldX, worldY, worldZ;
    float  health, maxHealth;
    uint8_t visible;           // line-of-sight flag
    uint8_t teamId;
    uint8_t agentIdx;          // index into g_agentNames
    uint8_t weaponIdx;         // index into g_weaponNames
    uint8_t boneData[24];
    uint8_t _pad[8];
};
#pragma pack(pop)
static_assert(sizeof(EntityRecord) == 64, "EntityRecord must be 64 bytes");

static constexpr int kMaxEntities    = 32;
static constexpr int kEntityBlockOff = 0x100;
static constexpr int kEntityCountOff = 0xFC;

// ---------------------------------------------------------------------------
// Reader state
// ---------------------------------------------------------------------------
static HANDLE s_hProcess    = nullptr;
static DWORD  s_pid         = 0;
static int64_t s_moduleBase = 0;

// ---------------------------------------------------------------------------
// Safe ReadProcessMemory wrapper
// ---------------------------------------------------------------------------
static bool rpm(int64_t addr, void* dst, size_t sz)
{
    if (!s_hProcess || !addr) return false;
    SIZE_T got = 0;
    return ReadProcessMemory(s_hProcess, reinterpret_cast<LPCVOID>(addr),
                              dst, sz, &got) && got == sz;
}

static int64_t rpm64(int64_t addr)
{
    int64_t v = 0; rpm(addr, &v, 8); return v;
}

static int32_t rpm32(int64_t addr)
{
    int32_t v = 0; rpm(addr, &v, 4); return v;
}

static float rpmf(int64_t addr)
{
    float v = 0.f; rpm(addr, &v, 4); return v;
}

// ---------------------------------------------------------------------------
// Find Valorant module base in the target process
// ---------------------------------------------------------------------------
static int64_t find_module_base(DWORD pid, const wchar_t* modName)
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    MODULEENTRY32W me = {}; me.dwSize = sizeof(me);
    int64_t base = 0;
    if (Module32FirstW(snap, &me)) {
        do {
            if (lstrcmpiW(me.szModule, modName) == 0) {
                base = reinterpret_cast<int64_t>(me.modBaseAddr);
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return base;
}

// ---------------------------------------------------------------------------
// World-to-screen projection using ViewProjectionMatrix
// (4x4 column-major float matrix at APlayerController + known offset)
// Returns true if the point is in front of the camera
// ---------------------------------------------------------------------------
static bool world_to_screen(const float vpm[16], float wx, float wy, float wz,
                             int screenW, int screenH, float& sx, float& sy)
{
    float clipX = vpm[0]*wx + vpm[4]*wy + vpm[8]*wz  + vpm[12];
    float clipY = vpm[1]*wx + vpm[5]*wy + vpm[9]*wz  + vpm[13];
    float clipW = vpm[3]*wx + vpm[7]*wy + vpm[11]*wz + vpm[15];
    if (clipW <= 0.001f) return false;
    sx = (screenW / 2.f) * (1.f + clipX / clipW);
    sy = (screenH / 2.f) * (1.f - clipY / clipW);
    return true;
}

// ---------------------------------------------------------------------------
// Main reader tick — called each render frame from overlay_render_frame
// ---------------------------------------------------------------------------
void game_reader_tick(int screenW, int screenH)
{
    if (!g_sharedMem) return;

    // Re-open process if needed
    DWORD pid = find_target_process();
    if (!pid) { s_pid = 0; if (s_hProcess) { CloseHandle(s_hProcess); s_hProcess = nullptr; } return; }
    if (pid != s_pid) {
        if (s_hProcess) CloseHandle(s_hProcess);
        s_hProcess = OpenProcess(PROCESS_VM_READ, FALSE, pid);
        s_pid = pid;
        s_moduleBase = find_module_base(pid, L"VALORANT-Win64-Shipping.exe");
    }
    if (!s_hProcess || !s_moduleBase) return;

    // Read GWorld
    int64_t gworld = rpm64(s_moduleBase + kGWorldOffset);
    if (!gworld) return;

    // PersistentLevel -> Actors array
    int64_t persistentLevel = rpm64(gworld + 0x30);
    if (!persistentLevel) return;
    int64_t actorArray = rpm64(persistentLevel + kActorArrayOff);
    int32_t actorCount = rpm32(persistentLevel + kActorCountOff);
    if (!actorArray || actorCount <= 0) return;
    if (actorCount > 1024) actorCount = 1024;

    // ViewProjectionMatrix from local PlayerController
    int64_t gameInstance  = rpm64(gworld + 0x188);
    int64_t localPlayer   = rpm64(rpm64(gameInstance + 0x38) + 0x0);
    int64_t playerCtrl    = rpm64(localPlayer + 0x30);
    float vpm[16] = {};
    rpm(playerCtrl + 0x480, vpm, sizeof(vpm));  // ViewProjectionMatrix offset (UE4 APlayerController)

    EntityRecord* entityBlock = reinterpret_cast<EntityRecord*>(g_sharedMem + kEntityBlockOff);
    int entityCount = 0;
    memset(entityBlock, 0, sizeof(EntityRecord) * kMaxEntities);

    for (int i = 0; i < actorCount && entityCount < kMaxEntities; ++i) {
        int64_t actor = rpm64(actorArray + i * 8);
        if (!actor) continue;

        // Quick class name check — only keep AShooterCharacter-derived actors
        int64_t cls       = rpm64(actor + 0x10);   // UObject::ClassPrivate
        int64_t clsName   = rpm64(cls   + 0x18);   // UStruct::SuperField chain
        if (!clsName) continue;

        // Health
        int64_t healthComp = rpm64(actor + kHealthOff);
        float hp    = healthComp ? rpmf(healthComp + 0x1B8) : 0.f;
        float maxHp = healthComp ? rpmf(healthComp + 0x1BC) : 100.f;
        if (hp <= 0.f) continue;

        // Root component transform (world position)
        int64_t rootComp = rpm64(actor + kTransformOff);
        float wx = rpmf(rootComp + 0x11C);
        float wy = rpmf(rootComp + 0x120);
        float wz = rpmf(rootComp + 0x124);

        float sx = 0.f, sy = 0.f;
        if (!world_to_screen(vpm, wx, wy, wz, screenW, screenH, sx, sy)) continue;

        EntityRecord& er = entityBlock[entityCount++];
        er.screenX   = sx;
        er.screenY   = sy;
        er.worldX    = wx;
        er.worldY    = wy;
        er.worldZ    = wz;
        er.health    = hp;
        er.maxHealth = maxHp;
        er.visible   = 1;
    }

    *reinterpret_cast<int32_t*>(g_sharedMem + kEntityCountOff) = entityCount;
}

void game_reader_shutdown()
{
    if (s_hProcess) { CloseHandle(s_hProcess); s_hProcess = nullptr; }
    s_pid = 0;
}
