// overlay_render.cpp

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include "imgui.h"

extern uint8_t* g_sharedMem;

// Entity record layout (game_reader.cpp writes this at g_sharedMem+0x100)
#pragma pack(push,1)
struct EntityRecord {
    float sx, sy;          // screen position (center)
    float wx, wy, wz;      // world position
    float hp, maxhp;
    uint8_t vis, team, agentIdx, weaponIdx;
    uint8_t boneData[24];  // 6 bones × (int16 sx, int16 sy)
    uint8_t pad[6];
};
#pragma pack(pop)

static constexpr int kMaxEnt    = 32;
static constexpr int kEntBlock  = 0x100;
static constexpr int kEntCount  = 0xFC;

// ---- helpers ----------------------------------------------------------------
static void draw_box(ImDrawList* dl, float cx, float cy,
                     float w, float h, ImU32 col)
{
    float l = cx - w/2, r = cx + w/2, t = cy - h, b = cy;
    dl->AddRect({l,t},{r,b}, col, 0.f, 0, 1.5f);
}

static void draw_health(ImDrawList* dl, float cx, float cy,
                        float h, float hp, float maxhp)
{
    float ratio = (maxhp > 0) ? hp/maxhp : 0;
    if (ratio > 1) ratio = 1;
    ImU32 bg  = IM_COL32(0,0,0,180);
    ImU32 fg  = ratio > 0.5f ? IM_COL32(0,255,0,255)
              : ratio > 0.25f? IM_COL32(255,165,0,255)
              :                 IM_COL32(255,0,0,255);
    float x = cx - h/2 - 6;
    dl->AddRectFilled({x, cy-h}, {x+4, cy}, bg);
    dl->AddRectFilled({x, cy - h*ratio}, {x+4, cy}, fg);
}

static void draw_bones(ImDrawList* dl, const EntityRecord& e, ImU32 col)
{
    // boneData: 6 pairs of int16 (pixel coords already projected)
    // pairs: 0=head 1=neck 2=chest 3=waist 4=lknee/rknee (reuse) 5=lfoot
    auto bone = [&](int i) -> ImVec2 {
        int16_t bx, by;
        memcpy(&bx, e.boneData + i*4,   2);
        memcpy(&by, e.boneData + i*4+2, 2);
        return { (float)bx, (float)by };
    };
    // head->neck->chest->waist  then  chest->knee->foot (simplified)
    static const int chain[][2] = {{0,1},{1,2},{2,3},{3,4},{4,5}};
    for (auto& p : chain) {
        ImVec2 a = bone(p[0]), b = bone(p[1]);
        if (a.x || a.y || b.x || b.y)
            dl->AddLine(a, b, col, 1.5f);
    }
}

// ---- ESP drawing ------------------------------------------------------------
static void draw_esp(ImDrawList* dl)
{
    if (!g_sharedMem[8]) return; // esp_enable

    int count = *reinterpret_cast<int32_t*>(g_sharedMem + kEntCount);
    if (count > kMaxEnt) count = kMaxEnt;
    auto* ents = reinterpret_cast<EntityRecord*>(g_sharedMem + kEntBlock);

    float alpha = *reinterpret_cast<float*>(g_sharedMem + 24);
    uint8_t a8  = (uint8_t)(alpha * 255);

    for (int i = 0; i < count; ++i) {
        const EntityRecord& e = ents[i];
        if (!e.vis || e.hp <= 0) continue;

        // estimate box height from distance (simple heuristic)
        float dist = sqrtf(e.wx*e.wx + e.wy*e.wy + e.wz*e.wz);
        float h = (dist > 0) ? 2200.f / dist : 80.f;
        float w = h * 0.45f;

        ImU32 col = (e.team == 1)
            ? IM_COL32(255, 80, 80, a8)
            : IM_COL32(80, 255, 80, a8);

        if (g_sharedMem[10]) draw_box(dl, e.sx, e.sy, w, h, col);
        if (g_sharedMem[12]) draw_health(dl, e.sx, e.sy, h, e.hp, e.maxhp);
        if (g_sharedMem[22]) draw_bones(dl, e, col);

        if (g_sharedMem[11]) {
            char buf[8]; snprintf(buf, sizeof(buf), "%.0f", e.hp);
            dl->AddText({e.sx - 10, e.sy - h - 14}, IM_COL32(255,255,255,a8), buf);
        }
        if (g_sharedMem[13]) { // distance
            float dm = sqrtf(e.wx*e.wx + e.wy*e.wy);
            char buf[16]; snprintf(buf, sizeof(buf), "%.0fm", dm/100.f);
            dl->AddText({e.sx, e.sy + 2}, IM_COL32(200,200,200,a8), buf);
        }
    }
}

// ---- aimbot -----------------------------------------------------------------
static void do_aimbot()
{
    if (!g_sharedMem[9]) return; // aim_enable
    if (!(GetAsyncKeyState(VK_RBUTTON) & 0x8000)) return; // right-click to aim

    float fov    = *reinterpret_cast<float*>(g_sharedMem + 32);
    float smooth = *reinterpret_cast<uint16_t*>(g_sharedMem + 20) / 100.0f;
    if (smooth < 0.01f) smooth = 0.01f;
    int   bone   = g_sharedMem[48]; // 0=head 1=chest 2=shift

    int count = *reinterpret_cast<int32_t*>(g_sharedMem + kEntCount);
    if (count > kMaxEnt) count = kMaxEnt;
    auto* ents = reinterpret_cast<EntityRecord*>(g_sharedMem + kEntBlock);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    float cx = sw / 2.f, cy = sh / 2.f;

    // Find closest target within FOV
    float bestDist = fov * fov;
    float bestX = 0, bestY = 0;
    bool  found = false;

    for (int i = 0; i < count; ++i) {
        const EntityRecord& e = ents[i];
        if (!e.vis || e.hp <= 0 || e.team == 0) continue;

        float tx = e.sx, ty = e.sy;
        if (bone == 0 && e.boneData[0]) { // head bone
            int16_t bx, by;
            memcpy(&bx, e.boneData, 2); memcpy(&by, e.boneData+2, 2);
            tx = (float)bx; ty = (float)by;
        }

        float dx = tx - cx, dy = ty - cy;
        float d2 = dx*dx + dy*dy;
        if (d2 < bestDist) { bestDist = d2; bestX = dx; bestY = dy; found = true; }
    }

    if (!found) return;

    // Smooth mouse movement
    float mx = bestX * (1.f - smooth);
    float my = bestY * (1.f - smooth);

    INPUT inp = {};
    inp.type           = INPUT_MOUSE;
    inp.mi.dwFlags     = MOUSEEVENTF_MOVE;
    inp.mi.dx          = (LONG)mx;
    inp.mi.dy          = (LONG)my;
    SendInput(1, &inp, sizeof(INPUT));
}

// ---- main render entry called each frame ------------------------------------
void render_all_overlays(bool menuVisible)
{
    if (!g_sharedMem) return;

    // Full-screen invisible window for DrawList
    ImGui::SetNextWindowPos({0,0});
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::SetNextWindowBgAlpha(0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0,0});
    ImGui::Begin("##esp_bg", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
    draw_esp(ImGui::GetWindowDrawList());
    ImGui::End();
    ImGui::PopStyleVar();

    if (menuVisible) {
        // Settings panel
        ImGui::SetNextWindowPos({10,10}, ImGuiCond_Once);
        ImGui::SetNextWindowBgAlpha(0.75f);
        ImGui::Begin(u8"菜单显示[HOME]", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);

        bool esp = g_sharedMem[8] != 0, aim = g_sharedMem[9] != 0;
        if (ImGui::Checkbox(u8"启用绘制", &esp)) g_sharedMem[8] = esp?1:0;
        if (ImGui::Checkbox(u8"启用自瞄", &aim)) g_sharedMem[9] = aim?1:0;

        int aimBone = g_sharedMem[48];
        if (ImGui::RadioButton(u8"头部",   &aimBone, 0)) g_sharedMem[48]=0;
        ImGui::SameLine();
        if (ImGui::RadioButton(u8"胸部",   &aimBone, 1)) g_sharedMem[48]=1;
        ImGui::SameLine();
        if (ImGui::RadioButton(u8"Shift锁头",&aimBone,2)) g_sharedMem[48]=2;

        int aimMethod = g_sharedMem[49];
        if (ImGui::RadioButton(u8"碰体判断",&aimMethod,0)) g_sharedMem[49]=0;
        ImGui::SameLine();
        if (ImGui::RadioButton(u8"算法",   &aimMethod,1)) g_sharedMem[49]=1;
        ImGui::SameLine();
        if (ImGui::RadioButton(u8"内存",   &aimMethod,2)) g_sharedMem[49]=2;

        ImGui::Separator();
        bool box=g_sharedMem[10]!=0, bone=g_sharedMem[22]!=0,
             name=g_sharedMem[11]!=0, weapon=g_sharedMem[50]!=0,
             health=g_sharedMem[12]!=0, fog=g_sharedMem[51]!=0;

        if (ImGui::Checkbox(u8"显示方框", &box))    g_sharedMem[10]=box?1:0;
        if (ImGui::Checkbox(u8"显示骨骼", &bone))   g_sharedMem[22]=bone?1:0;
        if (ImGui::Checkbox(u8"显示名字", &name))   g_sharedMem[11]=name?1:0;
        if (ImGui::Checkbox(u8"显示武器", &weapon)) g_sharedMem[50]=weapon?1:0;
        if (ImGui::Checkbox(u8"显示血条", &health)) g_sharedMem[12]=health?1:0;
        if (ImGui::Checkbox(u8"显示迷雾", &fog))    g_sharedMem[51]=fog?1:0;

        ImGui::Separator();
        ImGui::Text(u8"瞄准枪");
        float smooth = *reinterpret_cast<uint16_t*>(g_sharedMem+20)/100.f;
        if (ImGui::SliderFloat(u8"平滑度",&smooth,0.1f,1.f,"%.1f"))
            *reinterpret_cast<uint16_t*>(g_sharedMem+20)=(uint16_t)(smooth*100);
        float fov = *reinterpret_cast<float*>(g_sharedMem+32);
        if (ImGui::SliderFloat("FOV",&fov,1.f,180.f,"%.1f"))
            *reinterpret_cast<float*>(g_sharedMem+32)=fov;

        ImGui::Separator();
        ImGui::TextDisabled(u8"[右键] (Win+需要设置的热键)");
        ImGui::End();
    }

    // Run aimbot logic
    do_aimbot();
}
