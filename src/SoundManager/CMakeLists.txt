add_library(soundmanager STATIC
    SoundManager.cpp
)

target_include_directories(soundmanager PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(soundmanager PUBLIC dacom fl_compat readfile x86math)
