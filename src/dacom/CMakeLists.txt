add_library(dacom STATIC
    dacom.cpp
)

target_compile_definitions(dacom PRIVATE
    DACOM_EXPORTS
)

target_include_directories(dacom PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(dacom PUBLIC
    fl_compat
)
