add_library(fl_system STATIC
    system.cpp
)

target_include_directories(fl_system PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(fl_system PUBLIC
    dacom
    fl_compat
)
