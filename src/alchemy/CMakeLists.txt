add_library(alchemy STATIC
    alchemy.cpp
    alchemy_types.cpp
    alchemy_common.cpp
    alchemy_math.cpp
    alchemy_alchemy.cpp
    alchemy_fxruntime.cpp
    alchemy_effectarchetype.cpp
    alchemy_effectobject.cpp
    alchemy_float_forward.cpp
    alchemy_effectlibrary.cpp
    alchemy_genericfx.cpp
    alchemy_fields.cpp
    alchemy_emitters.cpp
    alchemy_appearances.cpp
    alchemy_ramp.cpp
    alchemy_nodelibrary.cpp
    alchemy_factory.cpp
    alchemy_material.cpp
)

target_include_directories(alchemy PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../compat
)

target_link_libraries(alchemy PUBLIC
    dacom
    engbase
    shading
    x86math
    readfile
    fl_compat
)
