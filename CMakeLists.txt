cmake_minimum_required(VERSION 3.20)
project(version_dll LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Output name must be "version" so Windows loads it as the proxy DLL.
# ---------------------------------------------------------------------------
add_library(version SHARED
    src/dllmain.cpp
    src/payload/payload_init.cpp
    src/payload/globals.cpp
    src/payload/init_strings.cpp
    src/payload/hook_engine.cpp
    src/payload/overlay_d3d_imgui.cpp
    src/payload/overlay_helpers.cpp
    src/payload/http_server.cpp
    src/payload/http_client.cpp
    src/payload/command_dispatch.cpp
    src/payload/license.cpp
    src/payload/config.cpp
    src/payload/config_file.cpp
    src/payload/overlay_render.cpp
    src/payload/overlay_ui.cpp
    src/payload/path_format.cpp
    src/payload/server_net.cpp
    src/payload/anti_debug.cpp
    src/payload/proto_decode.cpp
    src/payload/protocol.cpp
    src/payload/misc_funcs.cpp
    src/payload/runtime_helpers.cpp
    src/payload/game_reader.cpp
    src/payload/remaining_funcs.cpp
    # Real ImGui
    third_party/imgui_real/imgui.cpp
    third_party/imgui_real/imgui_draw.cpp
    third_party/imgui_real/imgui_tables.cpp
    third_party/imgui_real/imgui_widgets.cpp
    third_party/imgui_real/backends/imgui_impl_win32.cpp
    third_party/imgui_real/backends/imgui_impl_dx11.cpp
)

set_target_properties(version PROPERTIES OUTPUT_NAME "version")

# ---------------------------------------------------------------------------
# DEF file — proxy exports (version_orig.dll + kernel32 forwarding)
# ---------------------------------------------------------------------------
set_target_properties(version PROPERTIES
    LINK_FLAGS "/DEF:\"${CMAKE_SOURCE_DIR}/src/proxy/version.def\""
)

# ---------------------------------------------------------------------------
# Include paths
# ---------------------------------------------------------------------------
target_include_directories(version PRIVATE
    src/payload
    third_party/imgui_real
    third_party/imgui_real/backends
    third_party/Detours_real/include
    third_party/cpp-httplib
)

# ---------------------------------------------------------------------------
# System libraries (original PE imports)
# ---------------------------------------------------------------------------
target_link_libraries(version PRIVATE
    ws2_32
    d3d11
    dxgi
    d3dcompiler
    advapi32
    shlwapi
    iphlpapi
    dwmapi
    shell32
    user32
    gdi32
    imm32
    shcore
    urlmon
    wininet
    # Real Detours static lib (built via nmake in third_party/Detours_real)
    ${CMAKE_SOURCE_DIR}/third_party/Detours_real/lib.X64/detours.lib
)

# Link system version.lib via full path (can't use name "version" — conflicts with target name)
target_link_options(version PRIVATE
    "$<$<CXX_COMPILER_ID:MSVC>:version.lib>"
)

# ---------------------------------------------------------------------------
# MSVC-specific flags
# ---------------------------------------------------------------------------
if(MSVC)
    target_compile_options(version PRIVATE /W3 /MP /utf-8 /D_WINSOCK_DEPRECATED_NO_WARNINGS /D_CRT_SECURE_NO_WARNINGS)
    # x64 only
    if(NOT CMAKE_GENERATOR_PLATFORM STREQUAL "x64")
        message(WARNING "This project targets x64. Set -A x64.")
    endif()
endif()
