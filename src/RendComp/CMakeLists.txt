add_library(rendcomp STATIC
    Plugins.cpp
    RendComp.cpp
    RenderManager.cpp
    TriMesh.cpp
    VMeshLibrary.cpp
    VMeshPart.cpp
    VMeshWire.cpp
)

target_include_directories(rendcomp PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(rendcomp PUBLIC
    dacom
    x86math
    readfile
    shading
    fl_compat
)
