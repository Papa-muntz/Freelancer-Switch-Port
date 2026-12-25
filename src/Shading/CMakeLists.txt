add_library(shading STATIC
    Material.cpp
    MaterialAnimation.cpp
    MaterialBatcher.cpp
    MaterialLibrary.cpp
    MaterialRegex.cpp
    Shading.cpp
    TextureLibrary.cpp
)

target_include_directories(shading PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(shading PUBLIC
    dacom
    readfile
    fl_compat
)
