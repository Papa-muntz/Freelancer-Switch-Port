add_library(fl_server STATIC
    IServerImpl.cpp
    server_pub.cpp
    server_classes.cpp
    server_chat.cpp
    server_gameobject.cpp
    server_observer.cpp
    server_createinfo.cpp
    server_savegame.cpp
    server_savefile.cpp
    server_fuse.cpp
    server_loot.cpp
    server_mine.cpp
    server_guided.cpp
    server_countermeasure.cpp
    server_basedb.cpp
)

target_compile_definitions(fl_server PRIVATE
    SERVER_EXPORTS
)

target_include_directories(fl_server PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/src/include
    ${CMAKE_SOURCE_DIR}/src/compat
)

target_link_libraries(fl_server PUBLIC
    common
    dalib
    dacom
    fl_compat
)
