cmake_minimum_required(VERSION 3.16)
project(YurisEchoCustomLauncher LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "YurisEchoCustomLauncher targets Windows x86 only")
endif()

add_executable(YurisEchoLauncher WIN32 main.cpp)
set_target_properties(YurisEchoLauncher PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

if(MSVC)
    target_compile_options(YurisEchoLauncher PRIVATE /W4 /utf-8)
endif()

target_link_libraries(YurisEchoLauncher PRIVATE user32 kernel32 shell32)
