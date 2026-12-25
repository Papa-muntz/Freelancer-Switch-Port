add_library(thorn STATIC
    ThornModernAdapters.cpp
    Thorn.cpp
    ThornScene.cpp
    ThornControlCalls.cpp
    ParamCurve.cpp
    SplinePath.cpp
    ThornLua.cpp
    lua32/src/lapi.c
    lua32/src/lauxlib.c
    lua32/src/lbuffer.c
    lua32/src/lbuiltin.c
    lua32/src/ldo.c
    lua32/src/lfunc.c
    lua32/src/lgc.c
    lua32/src/llex.c
    lua32/src/lmem.c
    lua32/src/lobject.c
    lua32/src/lstate.c
    lua32/src/lstring.c
    lua32/src/ltable.c
    lua32/src/ltm.c
    lua32/src/lundump.c
    lua32/src/lvm.c
    lua32/src/lzio.c
    lua32/src/lib/lmathlib.c
    lua32/src/lib/liolib.c
    lua32/src/lib/lstrlib.c
    lua32/lparser_stub.c
)

target_include_directories(thorn PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/lua32/include
    ${CMAKE_CURRENT_SOURCE_DIR}/lua32/src
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(thorn PUBLIC dacom fl_compat readfile x86math)
