cmake_minimum_required(VERSION 3.16)
project(LuaAPI LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Statically link the CRT (/MT, /MTd for Debug) so the binaries do not
# depend on vcruntime140.dll / msvcp140.dll inside the game process.
cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Prevent windows.h min/max macros from breaking YRpp/std headers.
# FMT_CONSTEVAL= works around C7595 (bundled fmt v9 vs MSVC 19.4x+ consteval strictness).
add_compile_definitions(NOMINMAX FMT_CONSTEVAL=)

if (MSVC)
    add_compile_options(/utf-8)
endif()

# Lua static library (exclude standalone interpreters)
file(GLOB LUA_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/*.c)
list(REMOVE_ITEM LUA_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/lua.c)
list(REMOVE_ITEM LUA_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/luac.c)
list(REMOVE_ITEM LUA_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua/onelua.c)
add_library(lua STATIC ${LUA_SOURCES})
target_include_directories(lua PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua)

# MinHook (x86 trampoline hooking) - IS used and linked (LuaAPI + WeaponOverride hooks).
file(GLOB MINHOOK_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/src/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/src/hde/*.c
)
add_library(minhook STATIC ${MINHOOK_SOURCES})
target_include_directories(minhook PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/include)

# LuaAPI DLL
file(GLOB LUAAPI_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/generated/*.cpp)
list(FILTER LUAAPI_SOURCES EXCLUDE REGEX "\\.bak$")
add_library(LuaAPI SHARED ${LUAAPI_SOURCES})
target_include_directories(LuaAPI PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sol2/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/spdlog/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/YRpp
)
target_link_libraries(LuaAPI PRIVATE lua minhook)

# Copy scripts next to the DLL so the runtime can find scripts/init.lua
add_custom_command(TARGET LuaAPI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts
        $<TARGET_FILE_DIR:LuaAPI>/scripts
    COMMENT "Copying Lua scripts to output directory"
)

# Injector executable (native Win32 GUI, no console window)
set(APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/src/favicon.ico")
configure_file(src/injector_icon.rc.in
    ${CMAKE_CURRENT_BINARY_DIR}/injector_icon.rc @ONLY)
add_executable(injector WIN32 src/injector_gui.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/injector_icon.rc)
# Shipped as LMM.exe ("Lua Mod Manager"). The CMake target stays `injector`
# so existing build/scripts keep working.
set_target_properties(injector PROPERTIES OUTPUT_NAME "LMM")
target_compile_definitions(injector PRIVATE UNICODE _UNICODE)
target_link_libraries(injector PRIVATE user32 gdi32 shell32 dwmapi uxtheme)

# Auto-deploy binaries to the game directory (repo root) after a successful build.
# Turn it off (-DLUAAPI_COPY_TO_ROOT=OFF) to keep every build artifact in build\:
# nothing is written outside the build tree, so the game files stay untouched.
option(LUAAPI_COPY_TO_ROOT "Copy LuaAPI.dll/LMM.exe to the source root after build" ON)
if (LUAAPI_COPY_TO_ROOT)
    foreach(_target LuaAPI injector)
        add_custom_command(TARGET ${_target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:${_target}>
                ${CMAKE_SOURCE_DIR}
            COMMENT "Deploying ${_target} to game directory"
        )
    endforeach()
endif()
