cmake_minimum_required(VERSION 3.16)

find_package(SDL2 CONFIG QUIET)
find_package(SDL2_ttf CONFIG QUIET)

if(NOT SDL2_FOUND)
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        SDL2
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-2.30.8
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(SDL2)
    set(MMO_SDL2_TARGET SDL2::SDL2-static)
else()
    set(MMO_SDL2_TARGET SDL2::SDL2)
endif()

if(NOT SDL2_ttf_FOUND)
    if(NOT TARGET SDL2::SDL2)
        set(SDL2_DIR "${sdl2_BINARY_DIR}" CACHE PATH "")
    endif()
    include(FetchContent)
    FetchContent_Declare(
        SDL2_ttf
        GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
        GIT_TAG release-2.22.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(SDL2_ttf)
    set(MMO_SDL2_TTF_TARGET SDL2_ttf::SDL2_ttf-static)
else()
    set(MMO_SDL2_TTF_TARGET SDL2_ttf::SDL2_ttf)
endif()

set(MMO_GAME_SOURCES
    src/main.cpp
    src/net/tcp_session.cpp
    src/game/game_state.cpp
    src/app/game_app.cpp
    ../src/net/packet_codec.cpp
    ${PROTO_SRCS}
)

add_executable(mmo_game ${MMO_GAME_SOURCES})

target_include_directories(mmo_game PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_BINARY_DIR}
)

target_link_libraries(mmo_game PRIVATE
    ${MMO_PROTO_LIBS}
    ${MMO_SDL2_TARGET}
    ${MMO_SDL2_TTF_TARGET}
    Threads::Threads
)

if(WIN32)
    target_compile_definitions(mmo_game PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(mmo_game PRIVATE ws2_32)
endif()
