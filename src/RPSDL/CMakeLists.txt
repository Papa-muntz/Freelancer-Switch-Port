add_library(rpsdl STATIC
    RPSDL.cpp
    TexDecode.cpp
)

target_include_directories(rpsdl PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/include/render
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(rpsdl PUBLIC dacom fl_compat readfile)

if(SDL2_FOUND)
    target_compile_definitions(rpsdl PUBLIC RPSDL_HAVE_SDL2=1)
    target_include_directories(rpsdl PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(rpsdl PUBLIC ${SDL2_LIBRARIES})
endif()

if(APPLE)
    find_library(OPENGL_FRAMEWORK OpenGL)
    if(OPENGL_FRAMEWORK)
        target_compile_definitions(rpsdl PUBLIC RPSDL_HAVE_OPENGL=1)
        target_link_libraries(rpsdl PUBLIC ${OPENGL_FRAMEWORK})
    endif()
elseif(BUILD_SWITCH)
    target_compile_definitions(rpsdl PUBLIC RPSDL_HAVE_OPENGL=1)
    target_link_libraries(rpsdl PUBLIC GLESv2 EGL glapi)
endif()
