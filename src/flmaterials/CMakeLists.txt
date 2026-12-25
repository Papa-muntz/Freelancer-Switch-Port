add_library(flmaterials STATIC
    flmaterials.cpp
    MaterialImpl.cpp
    FLAppearance.cpp
)

target_include_directories(flmaterials PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(flmaterials PUBLIC
    dacom
    shading
    engbase
    fl_compat
)
