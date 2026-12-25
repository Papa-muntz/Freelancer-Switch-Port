cmake_minimum_required(VERSION 3.16)
project(FreelancerNative LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BUILD_SWITCH "Build for Nintendo Switch (NRO)" OFF)
option(ENABLE_DEV_DIAGNOSTICS "Enable developer logging" ON)

if(CMAKE_SYSTEM_NAME STREQUAL "Generic" OR DEFINED __SWITCH__)
    set(BUILD_SWITCH ON)
endif()

# Global definitions
add_definitions(
    -DFL_PORT
    -D_CRT_SECURE_NO_WARNINGS
)

if(NOT MSVC)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        add_compile_options(
            -fdeclspec
            -fms-extensions
        )
    else()
        add_compile_options(
            "-D__declspec(x)="
            "-D__cdecl="
            "-D__stdcall="
            "-D__thiscall="
            "-D__fastcall="
            "-D_alloca=__builtin_alloca"
            "$<$<COMPILE_LANGUAGE:CXX>:-fpermissive>"
        )
    endif()
    add_compile_options(
        -Wno-deprecated-declarations
        -Wno-ignored-attributes
    )
endif()

if(BUILD_SWITCH)
    add_definitions(
        -D__SWITCH__
        -D_LIBNX
    )
    if(DEFINED ENV{DEVKITPRO})
        file(TO_CMAKE_PATH "$ENV{DEVKITPRO}" _DKP)
    else()
        set(_DKP "/opt/devkitpro")
    endif()
    add_link_options(
        "-L${_DKP}/libnx/lib"
        "-L${_DKP}/portlibs/switch/lib"
    )
endif()

# Platform compatibility include
include_directories(
    src/compat
    src/include
)

# Find SDL2 if available on host
find_package(SDL2 QUIET)
if(NOT SDL2_FOUND)
    find_program(SDL2_CONFIG_EXECUTABLE NAMES sdl2-config)
    if(SDL2_CONFIG_EXECUTABLE)
        execute_process(COMMAND ${SDL2_CONFIG_EXECUTABLE} --cflags OUTPUT_VARIABLE SDL2_CFLAGS OUTPUT_STRIP_TRAILING_WHITESPACE)
        execute_process(COMMAND ${SDL2_CONFIG_EXECUTABLE} --libs OUTPUT_VARIABLE SDL2_LIBS OUTPUT_STRIP_TRAILING_WHITESPACE)
        string(REGEX REPLACE "-I" "" SDL2_INCLUDE_DIRS "${SDL2_CFLAGS}")
        separate_arguments(SDL2_INCLUDE_DIRS)
        list(FILTER SDL2_INCLUDE_DIRS EXCLUDE REGEX "^-D")
        set(SDL2_LIBRARIES ${SDL2_LIBS})
        set(SDL2_FOUND TRUE)
    endif()
endif()

# Core subsystems
add_subdirectory(src/compat)
add_subdirectory(src/dacom)
add_subdirectory(src/x86math)
add_subdirectory(src/ReadFile)
add_subdirectory(src/system)
add_subdirectory(src/DALib)
add_subdirectory(src/Shading)
add_subdirectory(src/RendComp)
add_subdirectory(src/EngBase)
add_subdirectory(src/flmaterials)
add_subdirectory(src/alchemy)
add_subdirectory(src/Deformable2)
add_subdirectory(src/RPSDL)
add_subdirectory(src/SoundStreamer)
add_subdirectory(src/SoundManager)
add_subdirectory(src/InputSDL)
add_subdirectory(src/Thorn)
add_subdirectory(src/ximage)
add_subdirectory(src/qhull)
add_subdirectory(src/Common)
add_subdirectory(src/Server)
add_subdirectory(src/Content)
add_subdirectory(src/imeui)
add_subdirectory(src/freelancer)

# Test executable (host verification)
if(NOT BUILD_SWITCH)
    add_executable(test_math tests/test_math.cpp)
    target_link_libraries(test_math PRIVATE
        x86math
        dacom
        fl_compat
    )

    add_executable(test_readfile tests/test_readfile.cpp)
    target_link_libraries(test_readfile PRIVATE
        readfile
        dacom
        fl_compat
    )

    add_executable(test_dalib tests/test_dalib.cpp)
    target_link_libraries(test_dalib PRIVATE
        dalib
        fl_system
        readfile
        dacom
        fl_compat
    )

    add_executable(test_shading tests/test_shading.cpp)
    target_link_libraries(test_shading PRIVATE
        shading
        dalib
        fl_system
        readfile
        dacom
        fl_compat
    )

    add_executable(test_rendcomp tests/test_rendcomp.cpp)
    target_link_libraries(test_rendcomp PRIVATE
        rendcomp
        shading
        dalib
        fl_system
        readfile
        x86math
        dacom
        fl_compat
    )

    add_executable(test_engbase tests/test_engbase.cpp)
    target_link_libraries(test_engbase PRIVATE
        engbase
        rendcomp
        shading
        dalib
        fl_system
        readfile
        x86math
        dacom
        fl_compat
    )

    add_executable(test_rpsdl tests/test_rpsdl.cpp)
    target_link_libraries(test_rpsdl PRIVATE
        rpsdl
        engbase
        rendcomp
        shading
        dalib
        fl_system
        readfile
        x86math
        dacom
        fl_compat
    )

    add_executable(test_sound tests/test_sound.cpp)
    target_link_libraries(test_sound PRIVATE
        soundmanager
        soundstreamer
        rpsdl
        engbase
        rendcomp
        shading
        dalib
        fl_system
        readfile
        x86math
        dacom
        fl_compat
    )

    add_executable(test_input tests/test_input.cpp)
    target_link_libraries(test_input PRIVATE
        inputsdl
        fl_compat
    )

    add_executable(test_common tests/test_common.cpp)
    target_link_libraries(test_common PRIVATE
        common
        soundmanager
        soundstreamer
        rpsdl
        engbase
        rendcomp
        shading
        dalib
        fl_system
        readfile
        x86math
        dacom
        fl_compat
    )

    add_executable(test_thorn tests/test_thorn.cpp)
    target_link_libraries(test_thorn PRIVATE
        thorn
        readfile
        x86math
        dacom
        fl_compat
    )
endif()

message(STATUS "Freelancer Native Port Configuration:")
message(STATUS "  Targeting Switch: ${BUILD_SWITCH}")
message(STATUS "  C++ Standard:     ${CMAKE_CXX_STANDARD}")
