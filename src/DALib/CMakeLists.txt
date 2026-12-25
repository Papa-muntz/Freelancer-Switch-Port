add_library(dalib STATIC
    DALib.cpp
    md5hash.cpp
)

if(NOT WIN32 OR BUILD_SWITCH)
    target_sources(dalib PRIVATE dalib_net_port_stub.cpp)
endif()

target_compile_definitions(dalib PRIVATE
    DALIB_EXPORTS
)

target_include_directories(dalib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(dalib PUBLIC
    dacom
    fl_system
    readfile
    fl_compat
)
