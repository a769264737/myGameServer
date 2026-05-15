cmake_minimum_required(VERSION 3.16)
project(myMMoServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Protobuf REQUIRED)
find_package(Threads REQUIRED)

set(PROTO_FILE ${CMAKE_CURRENT_SOURCE_DIR}/proto/messages.proto)
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILE})

set(SERVER_SOURCES
    src/main.cpp
    src/auth/mongo_auth_store.cpp
    src/common/logger.cpp
    src/game/common/game_utils.cpp
    src/game/battle/battle_service.cpp
    src/game/config/game_config_loader.cpp
    src/game/frame/frame_sync_service.cpp
    src/game/movement/movement_service.cpp
    src/net/packet_codec.cpp
    src/net/network_server.cpp
    src/net/proactor/proactor_factory.cpp
    src/net/proactor/linux_proactor.cpp
    src/net/proactor/windows_iocp_proactor.cpp
)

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
    ${Protobuf_INCLUDE_DIRS}
)
target_include_directories(mmo_client PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}
    ${Protobuf_INCLUDE_DIRS}
)

target_link_libraries(mmo_server PRIVATE
    ${Protobuf_LIBRARIES}
    Threads::Threads
)
target_link_libraries(mmo_client PRIVATE
    ${Protobuf_LIBRARIES}
    Threads::Threads
)

if(WIN32)
    target_link_libraries(mmo_server PRIVATE ws2_32 mswsock)
    target_link_libraries(mmo_client PRIVATE ws2_32)
else()
    target_link_libraries(mmo_server PRIVATE rt)
    target_link_libraries(mmo_client PRIVATE rt)
endif()
