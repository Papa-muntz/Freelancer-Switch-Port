if(NOT WIN32 OR BUILD_SWITCH)
    add_library(imeui STATIC imeui_port_stub.cpp)
else()
add_library(imeui STATIC
    CCaret.cpp
    CImeUiFont.cpp
    CInputBox.cpp
    IMEInputBox.cpp
    IMEFocus.cpp
    ImeUiCore.cpp
    ImeUiToolbar.cpp
    imeui_dllmain.cpp
)
endif()

target_include_directories(imeui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(imeui PUBLIC fl_compat)
