# GlitterBridge32: the 32-bit helper that runs SQ8L (A-007). A project of its own, because one
# CMake build tree has one architecture: the main CMakeLists.txt builds it with -A Win32.
cmake_minimum_required(VERSION 3.25)

project(GlitterBridge32 LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "GlitterBridge32 must be built for 32-bit x86 (-A Win32)")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no x86 runtime to install

add_executable(GlitterBridge32 WIN32
    BridgeMain.cpp
    BridgeStreamServer.cpp
    HelperApp.cpp
    LegacyPlugin.cpp)

target_include_directories(GlitterBridge32 PRIVATE ..)
target_compile_definitions(GlitterBridge32 PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
target_compile_options(GlitterBridge32 PRIVATE /W4 /permissive-)
target_link_libraries(GlitterBridge32 PRIVATE avrt ole32)
