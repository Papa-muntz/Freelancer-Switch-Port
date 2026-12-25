add_library(inputsdl STATIC
    SwitchInput.cpp
    dinput_sdl.cpp
)

target_include_directories(inputsdl PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(inputsdl PUBLIC fl_compat)

if(SDL2_FOUND)
    target_compile_definitions(inputsdl PUBLIC RPSDL_HAVE_SDL2=1)
    target_include_directories(inputsdl PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(inputsdl PUBLIC ${SDL2_LIBRARIES})
endif()
