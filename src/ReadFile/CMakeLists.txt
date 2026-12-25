add_library(readfile STATIC
    ReadFile.cpp
    DacomStricmp.cpp
)

target_include_directories(readfile PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(readfile PUBLIC
    dacom
    fl_compat
)
