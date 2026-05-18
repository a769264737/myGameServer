#pragma once

#include "game/game_state.h"
#include "net/tcp_session.h"

#include <SDL.h>
#include <SDL_ttf.h>

#include <string>

namespace mmo::app {

enum class Screen {
    Login,
    Hall,
    Battle,
};

class GameApp {
public:
    GameApp();
    ~GameApp();

    int Run(const std::string& host, uint16_t port, const std::string& account, const std::string& password);

private:
    bool Init();
    void Shutdown();
    void ProcessNetwork();
    void HandleEnvelope(const mmo::net::Envelope& env);
    void OnSdlEvent(const SDL_Event& ev);
    void Update(float dt);
    void Render();

    void DrawLogin();
    void DrawHall();
    void DrawBattle();
    void DrawLogPanel(int x, int y, int w, int h);
    void DrawText(const char* text, int x, int y, SDL_Color color, int size = 16);
    void DrawRect(int x, int y, int w, int h, SDL_Color color, bool fill = true);

    void TryConnect();
    void SendLogin();
    void SendSetName();
    void SendReset();
    void TryMove(uint32_t input_bits, const char* dir_name);
    void SubmitBattle();

    static bool CanWalk(const mmo::game::GameState& state, int x, int y, int floor, bool has_key);
    static const mmo::net::MapObjectState* MapObjAt(const mmo::game::GameState& state, int x, int y, int floor);

    std::string host_;
    uint16_t port_ = 5000;
    std::string account_;
    std::string password_;

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    TTF_Font* font_ = nullptr;
    TTF_Font* font_small_ = nullptr;

    mmo::net::TcpSession session_;
    mmo::game::GameState state_;
    Screen screen_ = Screen::Login;

    bool connecting_ = false;
    bool want_connect_ = true;
    int active_field_ = 0;  // 0 account, 1 password
    std::string name_input_;
    std::string battle_end_text_;
    bool running_ = true;
};

}  // namespace mmo::app
