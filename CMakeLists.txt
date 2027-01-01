cmake_minimum_required(VERSION 3.20)
project(in4_sc_ui LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(IN4_BUILD_TESTS "Build pure protocol/catalog unit tests" ON)
option(IN4_BUILD_PLUGIN "Build MetaHookSv client DLL (Win32 x86)" ON)

add_library(in4_core STATIC
    src/in4_net.cpp
    src/in4_cmd_guard.cpp
    src/in4_font.cpp
    src/in4_i18n.cpp
    src/in4_i18n_in4.cpp
    src/in4_showmenu.cpp
    src/in4_umenu.cpp
    src/catalog_loader.cpp
    src/in4_config.cpp
)
target_include_directories(in4_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(in4_core PRIVATE /utf-8 /W4)
else()
    target_compile_options(in4_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(IN4_BUILD_TESTS)
    enable_testing()
    add_executable(in4_protocol_tests tests/test_protocol.cpp)
    target_link_libraries(in4_protocol_tests PRIVATE in4_core)
    target_compile_definitions(in4_protocol_tests PRIVATE
        IN4_CATALOG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/catalog/shop_v1.json"
        IN4_ULT_CATALOG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/catalog/ult_v1.json"
        IN4_AW_CATALOG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/catalog/aw_v1.json"
        IN4_WM_CATALOG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/catalog/wm_v1.json"
        IN4_XP_CATALOG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/catalog/xp_v1.json"
        IN4_MAPS_CATALOG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/catalog/maps_v1.json"
        IN4_FARM_CATALOG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/catalog/farm_v1.json"
        IN4_UNIVERSAL_CFG_PATH="${CMAKE_CURRENT_SOURCE_DIR}/server/in4_universal_menu.cfg"
    )
    add_test(NAME in4_protocol_tests COMMAND in4_protocol_tests)
endif()

if(IN4_BUILD_PLUGIN)
    if(NOT WIN32)
        message(FATAL_ERROR "IN4_BUILD_PLUGIN requires Windows Win32 (GoldSrc / MetaHookSv x86).")
    endif()
    set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui" CACHE PATH "Path to pinned Dear ImGui")
    set(MH_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/metahooksv/MetaHook" CACHE PATH "Path to MetaHook core SDK")

    if(NOT EXISTS "${IMGUI_DIR}/imgui.h")
        message(FATAL_ERROR "Dear ImGui not found at ${IMGUI_DIR}.")
    endif()
    if(NOT EXISTS "${MH_DIR}/include/metahook.h")
        message(FATAL_ERROR "MetaHook core SDK not found at ${MH_DIR}.")
    endif()

    add_library(in4_imgui STATIC
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(in4_imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)

    add_library(in4_ui SHARED
        src/plugin_main.cpp
        src/in4_input.cpp
        src/shd_blur.cpp
        src/shd_theme.cpp
        src/ui_home.cpp
        src/ui_buy.cpp
        src/ui_ult.cpp
        src/ui_aw.cpp
        src/ui_wm.cpp
        src/ui_xp.cpp
        src/ui_tools.cpp
        src/ui_maps.cpp
        src/ui_farm.cpp
        src/ui_universal.cpp
        src/ui_showmenu.cpp
        ${MH_DIR}/include/HLSDK/common/interface.cpp
    )
    target_link_libraries(in4_ui PRIVATE in4_core in4_imgui opengl32 user32 gdi32)
    target_include_directories(in4_ui PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${MH_DIR}/include
        ${MH_DIR}/include/Interface
        ${MH_DIR}/include/HLSDK/common
        ${MH_DIR}/include/HLSDK/engine
        ${MH_DIR}/include/HLSDK/cl_dll
        ${MH_DIR}/include/HLSDK/public
        ${MH_DIR}/include/HLSDK/pm_shared
    )
    target_compile_definitions(in4_ui PRIVATE
        WIN32
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _CRT_SECURE_NO_WARNINGS
    )
    if(MSVC)
        target_compile_options(in4_ui PRIVATE /utf-8 /W3)
    endif()
    set_target_properties(in4_ui PROPERTIES OUTPUT_NAME "In4Ui")
endif()
