add_library(fl_compat STATIC
    fl_compat.cpp
    fl_pe_resources.cpp
    fl_vfs.cpp
    fl_win32_file.cpp
    fl_win32_sync.cpp
    dsound_sdl.cpp
)

target_include_directories(fl_compat PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

if(SDL2_FOUND)
    target_compile_definitions(fl_compat PUBLIC RPSDL_HAVE_SDL2=1)
    target_include_directories(fl_compat PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(fl_compat PUBLIC ${SDL2_LIBRARIES})
endif()
