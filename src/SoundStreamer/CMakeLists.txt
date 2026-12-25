add_library(soundstreamer STATIC
    SoundStreamer.cpp
)

target_include_directories(soundstreamer PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(soundstreamer PUBLIC dacom fl_compat readfile)
