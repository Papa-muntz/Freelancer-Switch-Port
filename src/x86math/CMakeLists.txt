add_library(x86math STATIC
    x86math.cpp
    dacom_stricmp.cpp
)

target_include_directories(x86math PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(x86math PUBLIC
    fl_compat
)
