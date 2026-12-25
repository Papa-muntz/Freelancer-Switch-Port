cmake_minimum_required(VERSION 3.15)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(SWITCH TRUE)

# Determine devkitPro location
if(DEFINED ENV{DEVKITPRO})
    file(TO_CMAKE_PATH "$ENV{DEVKITPRO}" DEVKITPRO)
else()
    if(CMAKE_HOST_WIN32)
        set(DEVKITPRO "C:/devkitPro")
    else()
        set(DEVKITPRO "/opt/devkitpro")
    endif()
endif()

if(NOT IS_DIRECTORY "${DEVKITPRO}")
    message(FATAL_ERROR "Could not find devkitPro. Set DEVKITPRO env var.")
endif()

set(DEVKITA64 "${DEVKITPRO}/devkitA64")
set(LIBNX "${DEVKITPRO}/libnx")
set(PORTLIBS "${DEVKITPRO}/portlibs/switch")

# Compilers
set(CMAKE_C_COMPILER "${DEVKITA64}/bin/aarch64-none-elf-gcc")
set(CMAKE_CXX_COMPILER "${DEVKITA64}/bin/aarch64-none-elf-g++")
set(CMAKE_ASM_COMPILER "${DEVKITA64}/bin/aarch64-none-elf-as")
set(CMAKE_LINKER "${DEVKITA64}/bin/aarch64-none-elf-ld")
set(CMAKE_AR "${DEVKITA64}/bin/aarch64-none-elf-gcc-ar" CACHE STRING "")
set(CMAKE_RANLIB "${DEVKITA64}/bin/aarch64-none-elf-gcc-ranlib" CACHE STRING "")

# Search paths
set(CMAKE_FIND_ROOT_PATH "${LIBNX}" "${PORTLIBS}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Switch flags
set(SWITCH_CFLAGS "-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -ftls-model=local-exec -fPIE -O3 -ffunction-sections -fdata-sections")
set(CMAKE_C_FLAGS_INIT "${SWITCH_CFLAGS}")
set(CMAKE_CXX_FLAGS_INIT "${SWITCH_CFLAGS}")

# Linker flags
# AGENT-NOTE: -Wl,--gc-sections pairs with -ffunction-sections / -fdata-sections above to strip unused code.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-specs=${LIBNX}/switch.specs -pie -Wl,--gc-sections")

include_directories(
    SYSTEM
    "${LIBNX}/include"
    "${PORTLIBS}/include"
)

link_directories(
    "${LIBNX}/lib"
    "${PORTLIBS}/lib"
)
