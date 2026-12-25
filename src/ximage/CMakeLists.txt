add_library(ximage STATIC
    ximage.cpp
)

target_include_directories(ximage PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(ximage PUBLIC
    dacom
    fl_compat
)
