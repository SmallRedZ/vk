// Redirect to real ImGui (third_party/imgui_real)
#pragma once
#include "../../imgui_real/imgui.h"
#include "../../imgui_real/backends/imgui_impl_win32.h"
#include "../../imgui_real/backends/imgui_impl_dx11.h"

// Compat shim: GetIO_Framerate used in overlay_render.cpp
namespace ImGui {
    inline float GetIO_Framerate() { return ImGui::GetIO().Framerate; }
}
