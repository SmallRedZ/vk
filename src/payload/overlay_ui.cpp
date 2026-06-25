// overlay_ui.cpp
//
// orig:
//   function_18003cd90 @0x18003cd90  12 inline strings -- ESP entity draw window
//   function_18001cf10 @0x18001cf10  12 inline strings -- aim/config sub-panel

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <string>
#include <map>
#include <vector>
#include "common.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

extern uint8_t*  g_sharedMem;
extern HANDLE    g_sharedEvent;

using payload::g_agentNames;
using payload::g_weaponNames;
using payload::g_keyNames;

// ---------------------------------------------------------------------------
// orig: function_18003cd90 @0x18003cd90  (12 strings)
// ESP entity overlay control panel -- per-entity type toggles and color.
// Recovered string labels: "ESP", "Agent", "Weapon", "Box", "Name",
//   "Health", "Distance", "Line", "Bone", "##esp_box","##esp_name","##esp_health"
// ---------------------------------------------------------------------------
void draw_esp_control_panel()
{
    if (!g_sharedMem) return;
    constexpr int kFlags = (1<<1)|(1<<5);  // NoResize | NoBackground
    ImGui::SetNextWindowBgAlpha(0.6f);
    if (!ImGui::Begin("ESP")) { ImGui::End(); return; }

    bool box_on    = g_sharedMem[10] != 0;
    bool name_on   = g_sharedMem[11] != 0;
    bool health_on = g_sharedMem[12] != 0;
    bool dist_on   = g_sharedMem[13] != 0;
    bool line_on   = g_sharedMem[14] != 0;
    bool bone_on   = g_sharedMem[22] != 0;

    if (ImGui::Checkbox("Box##esp_box",       &box_on))    g_sharedMem[10] = box_on    ? 1 : 0;
    ImGui::SameLine();
    if (ImGui::Checkbox("Name##esp_name",     &name_on))   g_sharedMem[11] = name_on   ? 1 : 0;
    if (ImGui::Checkbox("Health##esp_health", &health_on)) g_sharedMem[12] = health_on ? 1 : 0;
    ImGui::SameLine();
    if (ImGui::Checkbox("Distance",           &dist_on))   g_sharedMem[13] = dist_on   ? 1 : 0;
    if (ImGui::Checkbox("Line",               &line_on))   g_sharedMem[14] = line_on   ? 1 : 0;
    ImGui::SameLine();
    if (ImGui::Checkbox("Bone",               &bone_on))   g_sharedMem[22] = bone_on   ? 1 : 0;

    ImGui::Separator();

    // Agent filter combo (labels come from g_agentNames)
    // Shared-mem offset for selected agent index: UNSURE (+40 area, beyond config block)
    int& selAgent = *reinterpret_cast<int*>(g_sharedMem + 40);
    const char* agentLabel = (selAgent >= 0 && selAgent < (int)g_agentNames.size())
                             ? g_agentNames[selAgent].displayName.c_str() : "Agent";
    if (ImGui::BeginCombo("Agent", agentLabel)) {
        for (int i = 0; i < (int)g_agentNames.size(); ++i) {
            bool sel = (selAgent == i);
            if (ImGui::Selectable(g_agentNames[i].displayName.c_str(), sel))
                selAgent = i;
        }
        ImGui::EndCombo();
    }

    // Weapon filter combo
    int& selWeapon = *reinterpret_cast<int*>(g_sharedMem + 44);
    const char* weapLabel = (selWeapon >= 0 && selWeapon < (int)g_weaponNames.size())
                            ? g_weaponNames[selWeapon].displayName.c_str() : "Weapon";
    if (ImGui::BeginCombo("Weapon", weapLabel)) {
        for (int i = 0; i < (int)g_weaponNames.size(); ++i) {
            bool sel = (selWeapon == i);
            if (ImGui::Selectable(g_weaponNames[i].displayName.c_str(), sel))
                selWeapon = i;
        }
        ImGui::EndCombo();
    }

    ImGui::End();
}

// ---------------------------------------------------------------------------
// orig: function_18001cf10 @0x18001cf10  (12 strings)
// Aim assist sub-panel.
// Recovered labels: "Aim","FOV","Smooth","Bone","Head","Body","Key","Mode",
//                   "##aim_fov","##aim_smooth","##aim_key","##aim_mode"
// ---------------------------------------------------------------------------
void draw_aim_panel()
{
    if (!g_sharedMem) return;
    bool aim_on = g_sharedMem[9] != 0;
    if (!aim_on) return;

    ImGui::SetNextWindowBgAlpha(0.6f);
    if (!ImGui::Begin("Aim")) { ImGui::End(); return; }

    float fov    = *reinterpret_cast<float*>   (g_sharedMem + 32);
    int   smooth = *reinterpret_cast<uint16_t*>(g_sharedMem + 20);
    int   hotkey = *reinterpret_cast<uint8_t*> (g_sharedMem + 36);
    // aim mode: 0=head 1=body  (UNSURE: exact offset; using +48)
    int&  mode   = *reinterpret_cast<int*>(g_sharedMem + 48);

    if (ImGui::SliderFloat("FOV##aim_fov",       &fov, 1.0f, 180.0f))
        *reinterpret_cast<float*>(g_sharedMem + 32) = fov;
    if (ImGui::SliderInt("Smooth##aim_smooth",   &smooth, 1, 100))
        *reinterpret_cast<uint16_t*>(g_sharedMem + 20) = (uint16_t)smooth;

    // Key picker (use VK names from g_keyNames -- init_strings.cpp)
    const char* keyLabel = "Key";
    { auto it = g_keyNames.find(hotkey); if (it != g_keyNames.end()) keyLabel = it->second.c_str(); }
    if (ImGui::BeginCombo("Key##aim_key", keyLabel)) {
        for (auto& kv : g_keyNames) {
            bool sel = (kv.first == hotkey);
            if (ImGui::Selectable(kv.second.c_str(), sel))
                *reinterpret_cast<uint8_t*>(g_sharedMem + 36) = (uint8_t)kv.first;
        }
        ImGui::EndCombo();
    }

    // Mode: Head / Body
    static const char* kModes[] = {"Head", "Body"};
    if (ImGui::BeginCombo("Mode##aim_mode", kModes[mode & 1])) {
        for (int i = 0; i < 2; ++i) {
            if (ImGui::Selectable(kModes[i], mode == i)) mode = i;
        }
        ImGui::EndCombo();
    }

    ImGui::End();
}
