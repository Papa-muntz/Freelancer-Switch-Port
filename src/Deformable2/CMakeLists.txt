add_library(deformable2 STATIC
    Deformable2.cpp
    EyeMaterial.cpp
)

target_include_directories(deformable2 PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(deformable2 PUBLIC
    dacom
    engbase
    shading
    rendcomp
    x86math
    readfile
    fl_compat
)

target_compile_definitions(deformable2 PRIVATE
    G_Engine=G_DeformEngine
)
