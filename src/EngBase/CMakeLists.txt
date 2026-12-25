add_library(engbase STATIC
    EngBase.cpp
    EngBaseMixer.cpp
)

target_include_directories(engbase PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(engbase PUBLIC
    dacom
    x86math
    readfile
    fl_compat
)
