cmake_minimum_required(VERSION 3.16)
project(myMMoServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

if(WIN32)
    list(APPEND CMAKE_PREFIX_PATH "C:/vcpkg/installed/x64-windows")
endif()

find_package(Protobuf CONFIG QUIET)
if(NOT Protobuf_FOUND)
    find_package(Protobuf REQUIRED)
endif()

set(PROTO_FILE ${CMAKE_CURRENT_SOURCE_DIR}/proto/messages.proto)
if(TARGET protobuf::libprotobuf)
    protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILE})
    set(MMO_PROTO_LIBS protobuf::libprotobuf)
else()
    protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILE})
    set(MMO_PROTO_LIBS ${Protobuf_LIBRARIES})
    if(WIN32)
        list(FILTER MMO_PROTO_LIBS EXCLUDE REGEX "\\.dll$")
        if(NOT MMO_PROTO_LIBS)
            find_library(MMO_PROTOBUF_LIB NAMES libprotobuf protobuf
                PATHS "C:/vcpkg/installed/x64-windows/lib" REQUIRED)
            set(MMO_PROTO_LIBS ${MMO_PROTOBUF_LIB})
        endif()
    endif()
endif()

set(SERVER_SOURCES
    src/main.cpp
    src/auth/mongo_auth_store.cpp
    src/common/logger.cpp
    src/common/platform_utils.cpp
    src/game/common/game_utils.cpp
    src/game/battle/battle_service.cpp
    src/game/config/game_config_loader.cpp
    src/game/frame/frame_sync_service.cpp
    src/game/movement/movement_service.cpp
    src/net/packet_codec.cpp
    src/net/network_server.cpp
    src/net/proactor/proactor_factory.cpp
    src/net/proactor/windows_iocp_proactor.cpp
)

if(NOT WIN32)
    list(APPEND SERVER_SOURCES src/net/proactor/linux_proactor.cpp)
endif()

add_executable(mmo_server
    ${SERVER_SOURCES}
    ${PROTO_SRCS}
    ${PROTO_HDRS}
)

add_executable(mmo_client
    src/client/main.cpp
    src/net/packet_codec.cpp
    ${PROTO_SRCS}
    ${PROTO_HDRS}
)

target_include_directories(mmo_server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}
)
target_include_directories(mmo_client PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}
)

if(NOT TARGET protobuf::libprotobuf)
    target_include_directories(mmo_server PRIVATE ${Protobuf_INCLUDE_DIRS})
    target_include_directories(mmo_client PRIVATE ${Protobuf_INCLUDE_DIRS})
endif()

target_link_libraries(mmo_server PRIVATE ${MMO_PROTO_LIBS} Threads::Threads)
target_link_libraries(mmo_client PRIVATE ${MMO_PROTO_LIBS} Threads::Threads)

if(WIN32)
    target_compile_definitions(mmo_server PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_compile_definitions(mmo_client PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(mmo_server PRIVATE ws2_32 mswsock)
    target_link_libraries(mmo_client PRIVATE ws2_32)
else()
    target_link_libraries(mmo_server PRIVATE rt)
    target_link_libraries(mmo_client PRIVATE rt)
endif()

option(MMO_BUILD_GAME "Build native SDL2 game client (mmo_game)" ON)
if(MMO_BUILD_GAME)
    add_subdirectory(game-client)
endif()
