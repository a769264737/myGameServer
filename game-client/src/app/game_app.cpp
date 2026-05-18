#include "app/game_app.h"

#include "msg_ids.hpp"

#include <chrono>
#include <algorithm>
#include <cstring>
#include <iostream>
#include <sstream>

namespace mmo::app {
namespace {

uint64_t NowMs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
}

SDL_Color C(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return SDL_Color{r, g, b, a};
}

}  // namespace

GameApp::GameApp() = default;

GameApp::~GameApp() {
    Shutdown();
}

bool GameApp::Init() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << std::endl;
        return false;
    }
    if (TTF_Init() != 0) {
        std::cerr << "TTF_Init failed: " << TTF_GetError() << std::endl;
        return false;
    }

    window_ = SDL_CreateWindow("MMO Game", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               1280, 800, SDL_WINDOW_SHOWN);
    if (!window_) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << std::endl;
        return false;
    }
    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << std::endl;
        return false;
    }

    const char* font_paths[] = {
        "C:/Windows/Fonts/msyh.ttc",
        "C:/Windows/Fonts/simhei.ttf",
        "C:/Windows/Fonts/arial.ttf",
    };
    for (const char* path : font_paths) {
        font_ = TTF_OpenFont(path, 18);
        if (font_) {
            font_small_ = TTF_OpenFont(path, 14);
            break;
        }
    }
    if (!font_) {
        std::cerr << "TTF_OpenFont failed: " << TTF_GetError() << std::endl;
        return false;
    }
    if (!font_small_) {
        font_small_ = font_;
    }

    SDL_StartTextInput();
  return true;
}

void GameApp::Shutdown() {
    session_.Disconnect();
    if (font_small_ && font_small_ != font_) {
        TTF_CloseFont(font_small_);
    }
    font_small_ = nullptr;
    if (font_) {
        TTF_CloseFont(font_);
        font_ = nullptr;
    }
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    TTF_Quit();
    SDL_Quit();
}

int GameApp::Run(const std::string& host, uint16_t port, const std::string& account,
                 const std::string& password) {
    host_ = host;
    port_ = port;
    account_ = account;
    password_ = password;
    name_input_ = account;

    if (!Init()) {
        return 1;
    }

    state_.AddLog("INFO", "MMO 原生客户端 — 直连 TCP " + host_ + ":" + std::to_string(port_));

    uint64_t last_tick = NowMs();
    while (running_) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            OnSdlEvent(ev);
        }
        ProcessNetwork();

        const uint64_t now = NowMs();
        const float dt = static_cast<float>(now - last_tick) / 1000.f;
        last_tick = now;
        Update(dt);

        SDL_SetRenderDrawColor(renderer_, 15, 23, 42, 255);
        SDL_RenderClear(renderer_);
        Render();
        SDL_RenderPresent(renderer_);
    }
    return 0;
}

void GameApp::DrawText(const char* text, int x, int y, SDL_Color color, int size) {
    TTF_Font* f = size <= 14 ? font_small_ : font_;
    if (!f || !text) {
        return;
    }
    SDL_Surface* surface = TTF_RenderUTF8_Blended(f, text, color);
    if (!surface) {
        return;
    }
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surface);
  SDL_FreeSurface(surface);
    if (!tex) {
        return;
    }
    SDL_Rect dst{x, y, 0, 0};
    SDL_QueryTexture(tex, nullptr, nullptr, &dst.w, &dst.h);
    SDL_RenderCopy(renderer_, tex, nullptr, &dst);
    SDL_DestroyTexture(tex);
}

void GameApp::DrawRect(int x, int y, int w, int h, SDL_Color color, bool fill) {
    SDL_Rect r{x, y, w, h};
    if (fill) {
        SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
        SDL_RenderFillRect(renderer_, &r);
    } else {
        SDL_SetRenderDrawColor(renderer_, color.r, color.g, color.b, color.a);
        SDL_RenderDrawRect(renderer_, &r);
    }
}

void GameApp::DrawLogPanel(int x, int y, int w, int h) {
    DrawRect(x, y, w, h, C(2, 6, 23), true);
    DrawRect(x, y, w, h, C(51, 65, 85), false);
    int ly = y + 8;
    const int start = static_cast<int>(state_.log_lines.size()) > 12
                          ? static_cast<int>(state_.log_lines.size()) - 12
                          : 0;
    for (int i = start; i < static_cast<int>(state_.log_lines.size()); ++i) {
        DrawText(state_.log_lines[static_cast<size_t>(i)].c_str(), x + 8, ly, C(148, 163, 184), 14);
        ly += 18;
    }
}

void GameApp::TryConnect() {
    if (session_.IsConnected() || connecting_) {
        return;
    }
    connecting_ = true;
    state_.AddLog("INFO", "正在连接服务器...");
    if (session_.Connect(host_, port_)) {
        state_.AddLog("OK", "已连接服务器");
        want_connect_ = false;
    } else {
        state_.AddLog("ERR", "连接失败，2 秒后重试");
        want_connect_ = true;
    }
    connecting_ = false;
}

void GameApp::SendLogin() {
    if (!session_.IsConnected()) {
        state_.AddLog("WARN", "未连接");
        return;
    }
    mmo::net::LoginReq req;
    req.set_account(account_);
    req.set_password(password_);
    std::string payload;
    req.SerializeToString(&payload);
    session_.SendEnvelope(mmo::msg::kLoginReq, payload);
    state_.AddLog("INFO", "发送登录: " + account_);
}

void GameApp::SendSetName() {
    if (!state_.logged_in || name_input_.empty()) {
        return;
    }
    mmo::net::SetNameReq req;
    req.set_name(name_input_);
    std::string payload;
    req.SerializeToString(&payload);
    session_.SendEnvelope(mmo::msg::kSetNameReq, payload);
}

void GameApp::SendReset() {
    if (!state_.logged_in) {
        return;
    }
    mmo::net::ResetPlayerReq req;
    std::string payload;
    req.SerializeToString(&payload);
    session_.SendEnvelope(mmo::msg::kResetPlayerReq, payload);
}

void GameApp::TryMove(uint32_t input_bits, const char* dir_name) {
    if (!state_.logged_in || state_.in_battle) {
        return;
    }
    const mmo::net::PlayerGridState my = state_.GetMyStateForRender();
    if (my.user_id() == 0) {
        return;
    }
    if (state_.pending_move_frame_id >= 0) {
        state_.AddLog("WARN", std::string("等待确认: ") + dir_name);
        return;
    }

    int nx = static_cast<int>(my.x());
    int ny = static_cast<int>(my.y());
    if (input_bits == mmo::msg::kInputUp) {
        ny -= 1;
    } else if (input_bits == mmo::msg::kInputDown) {
        ny += 1;
    } else if (input_bits == mmo::msg::kInputLeft) {
        nx -= 1;
    } else if (input_bits == mmo::msg::kInputRight) {
        nx += 1;
    }

    const int floor = my.has_floor() ? static_cast<int>(my.floor()) : 1;
    if (!CanWalk(state_, nx, ny, floor, my.has_key())) {
        state_.AddLog("WARN", std::string("无法移动: ") + dir_name);
        return;
    }

    mmo::net::FrameInputReq req;
    req.set_frame_id(state_.frame_id);
    req.set_input_bits(input_bits);
    std::string payload;
    req.SerializeToString(&payload);
    session_.SendEnvelope(mmo::msg::kFrameInputReq, payload);
    state_.pending_move_frame_id = static_cast<int>(state_.frame_id);
    state_.pred_x = nx;
    state_.pred_y = ny;
    state_.AddLog("INFO", std::string("移动 ") + dir_name + " frame=" + std::to_string(state_.frame_id));
}

const mmo::net::MapObjectState* GameApp::MapObjAt(const mmo::game::GameState& state, int x, int y,
                                                  int floor) {
    for (const auto& m : state.map_objects) {
        const int f = m.has_floor() ? static_cast<int>(m.floor()) : 1;
        if (f == floor && static_cast<int>(m.x()) == x && static_cast<int>(m.y()) == y) {
            return &m;
        }
    }
    return nullptr;
}

bool GameApp::CanWalk(const mmo::game::GameState& state, int x, int y, int floor, bool has_key) {
    if (x < 0 || y < 0 || x >= mmo::msg::kMapSize || y >= mmo::msg::kMapSize) {
        return false;
    }
    const mmo::net::MapObjectState* obj = MapObjAt(state, x, y, floor);
    if (!obj) {
        return true;
    }
    if (obj->type() == "wall") {
        return false;
    }
    if (obj->type() == "door_locked") {
        return has_key;
    }
    if (obj->type() == "chest") {
        return false;
    }
    return true;
}

void GameApp::SubmitBattle() {
    if (!state_.in_battle || state_.battle_submitting || state_.battle_path.size() < 2) {
        return;
    }
    mmo::net::BattleMoveReq req;
    for (const auto& p : state_.battle_path) {
        mmo::net::BattleOrbPos* pos = req.add_path();
        pos->set_x(static_cast<uint32_t>(p.x));
        pos->set_y(static_cast<uint32_t>(p.y));
    }
    std::string payload;
    req.SerializeToString(&payload);
    session_.SendEnvelope(mmo::msg::kBattleMoveReq, payload);
    state_.battle_submitting = true;
    state_.AddLog("INFO", "提交战斗路径");
}

void GameApp::ProcessNetwork() {
    if (want_connect_ && !session_.IsConnected()) {
        TryConnect();
    }
    mmo::net::Envelope env;
    while (session_.PopEnvelope(&env)) {
        HandleEnvelope(env);
    }
    if (!session_.IsConnected() && screen_ != Screen::Login) {
        screen_ = Screen::Login;
        state_.logged_in = false;
        state_.LeaveBattle();
        want_connect_ = true;
    }
}

void GameApp::HandleEnvelope(const mmo::net::Envelope& env) {
    switch (env.msg_id()) {
        case mmo::msg::kLoginRsp: {
            mmo::net::LoginRsp rsp;
            if (!rsp.ParseFromString(env.payload())) {
                return;
            }
            if (rsp.ok()) {
                state_.logged_in = true;
                state_.user_id = rsp.user_id();
                state_.player_name.clear();
                state_.frame_id = 1;
                state_.pending_move_frame_id = -1;
                screen_ = Screen::Hall;
                state_.AddLog("OK", "登录成功 user_id=" + std::to_string(state_.user_id));
            } else {
                state_.logged_in = false;
                state_.AddLog("ERR", "登录失败: " + rsp.reason());
            }
            break;
        }
        case mmo::msg::kLobbyStateNtf: {
            mmo::net::LobbyStateNtf ntf;
            if (ntf.ParseFromString(env.payload())) {
                state_.ApplyLobby(ntf);
                if (screen_ != Screen::Battle) {
                    screen_ = Screen::Hall;
                }
            }
            break;
        }
        case mmo::msg::kFrameUpdateNtf: {
            mmo::net::FrameUpdateNtf ntf;
            if (ntf.ParseFromString(env.payload())) {
                state_.ApplyFrame(ntf);
            }
            break;
        }
        case mmo::msg::kSetNameRsp: {
            mmo::net::SetNameRsp rsp;
            if (rsp.ParseFromString(env.payload()) && rsp.ok()) {
                state_.player_name = rsp.name();
                state_.AddLog("OK", "昵称: " + state_.player_name);
            }
            break;
        }
        case mmo::msg::kResetPlayerRsp: {
            mmo::net::ResetPlayerRsp rsp;
            if (rsp.ParseFromString(env.payload()) && rsp.ok()) {
                state_.defeated_locked = false;
                state_.AddLog("OK", "角色已重置");
            }
            break;
        }
        case mmo::msg::kBattleStartNtf: {
            mmo::net::BattleStartNtf ntf;
            if (!ntf.ParseFromString(env.payload())) {
                return;
            }
            state_.in_battle = true;
            state_.battle = mmo::game::BattleState();
            state_.battle.floor = ntf.floor();
            state_.battle.monster_name = ntf.monster_name();
            state_.battle.monster_hp = ntf.monster_hp();
            state_.battle.monster_hp_max = ntf.monster_hp();
            state_.battle.player_hp = ntf.player_hp();
            state_.battle.player_hp_max = ntf.player_hp();
            state_.battle.board_width = ntf.board_width() ? ntf.board_width() : 6;
            state_.battle.board_height = ntf.board_height() ? ntf.board_height() : 5;
            state_.battle.move_time_limit_ms = ntf.move_time_limit_ms() ? ntf.move_time_limit_ms() : 6000;
            state_.battle.deadline_ms = static_cast<int64_t>(NowMs()) + state_.battle.move_time_limit_ms;
            state_.battle.board_orbs.clear();
            for (int i = 0; i < ntf.board_orbs_size(); ++i) {
                state_.battle.board_orbs.push_back(ntf.board_orbs(i));
            }
            state_.battle_path.clear();
            state_.battle_submitting = false;
            state_.battle_end_pending = false;
            screen_ = Screen::Battle;
            state_.AddLog("OK", "进入战斗: " + state_.battle.monster_name);
            break;
        }
        case mmo::msg::kBattleResolveNtf: {
            mmo::net::BattleResolveNtf rsp;
            if (!rsp.ParseFromString(env.payload()) || !state_.in_battle) {
                return;
            }
            state_.battle_submitting = false;
            if (!rsp.ok()) {
                state_.AddLog("ERR", "战斗结算失败: " + rsp.reason());
                return;
            }
            state_.battle.monster_hp = rsp.monster_hp();
            state_.battle.player_hp = rsp.player_hp();
            state_.battle.board_orbs.clear();
            for (int i = 0; i < rsp.board_orbs_size(); ++i) {
                state_.battle.board_orbs.push_back(rsp.board_orbs(i));
            }
            state_.battle.deadline_ms = static_cast<int64_t>(NowMs()) + state_.battle.move_time_limit_ms;
            state_.battle_path.clear();
            break;
        }
        case mmo::msg::kBattleEndNtf: {
            mmo::net::BattleEndNtf ntf;
            if (!ntf.ParseFromString(env.payload())) {
                return;
            }
            state_.battle_end_pending = true;
            battle_end_text_ = ntf.victory() ? "胜利！" : "战败...";
            if (!ntf.victory()) {
                state_.defeated_locked = true;
            }
            break;
        }
        case mmo::msg::kBattleEventNtf: {
            mmo::net::BattleEventNtf ntf;
            if (ntf.ParseFromString(env.payload())) {
                state_.AddLog("INFO", ntf.text().empty() ? "战斗事件" : ntf.text());
            }
            break;
        }
        default:
            break;
    }
}

void GameApp::OnSdlEvent(const SDL_Event& ev) {
    if (ev.type == SDL_QUIT) {
        running_ = false;
        return;
    }
    if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) {
        if (screen_ == Screen::Battle && state_.battle_end_pending) {
            state_.LeaveBattle();
            screen_ = Screen::Hall;
        } else {
            running_ = false;
        }
        return;
    }

    if (screen_ == Screen::Login) {
        if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
            const int mx = ev.button.x;
            active_field_ = (mx < 640) ? 0 : 1;
        }
        if (ev.type == SDL_TEXTINPUT) {
            if (active_field_ == 0) {
                account_ += ev.text.text;
            } else {
                password_ += ev.text.text;
            }
        }
        if (ev.type == SDL_KEYDOWN) {
            if (ev.key.keysym.sym == SDLK_TAB) {
                active_field_ = 1 - active_field_;
            } else if (ev.key.keysym.sym == SDLK_BACKSPACE) {
                if (active_field_ == 0 && !account_.empty()) {
                    account_.pop_back();
                } else if (active_field_ == 1 && !password_.empty()) {
                    password_.pop_back();
                }
            } else if (ev.key.keysym.sym == SDLK_RETURN) {
                if (!session_.IsConnected()) {
                    TryConnect();
                } else {
                    SendLogin();
                }
            }
        }
        return;
    }

    if (screen_ == Screen::Hall && ev.type == SDL_TEXTINPUT) {
        name_input_ += ev.text.text;
        return;
    }

    if (screen_ == Screen::Hall && ev.type == SDL_KEYDOWN) {
        if (ev.key.keysym.sym == SDLK_BACKSPACE && !name_input_.empty()) {
            name_input_.pop_back();
            return;
        }
        if (state_.defeated_locked) {
            if (ev.key.keysym.sym == SDLK_r) {
                SendReset();
            }
            return;
        }
        switch (ev.key.keysym.sym) {
            case SDLK_UP:
            case SDLK_w:
                TryMove(mmo::msg::kInputUp, "上");
                break;
            case SDLK_DOWN:
            case SDLK_s:
                TryMove(mmo::msg::kInputDown, "下");
                break;
            case SDLK_LEFT:
            case SDLK_a:
                TryMove(mmo::msg::kInputLeft, "左");
                break;
            case SDLK_RIGHT:
            case SDLK_d:
                TryMove(mmo::msg::kInputRight, "右");
                break;
            case SDLK_n:
                SendSetName();
                break;
            case SDLK_r:
                SendReset();
                break;
            default:
                break;
        }
    }

    if (screen_ == Screen::Battle) {
        if (state_.battle_end_pending && ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_RETURN) {
            state_.LeaveBattle();
            screen_ = Screen::Hall;
            return;
        }
        if (ev.type == SDL_MOUSEBUTTONDOWN && !state_.battle_submitting && !state_.battle_end_pending) {
            const int cell = 52;
            const int gap = 6;
            const int step = cell + gap;
            const int bw = static_cast<int>(state_.battle.board_width);
            const int bh = static_cast<int>(state_.battle.board_height);
            const int ox = 80;
            const int oy = 120;
            const int mx = ev.button.x;
            const int my = ev.button.y;
            const int gx = (mx - ox) / step;
            const int gy = (my - oy) / step;
            if (gx >= 0 && gx < bw && gy >= 0 && gy < bh) {
                mmo::game::OrbPos p{gx, gy};
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    if (state_.battle_path.empty()) {
                        state_.battle_path.push_back(p);
                    } else {
                        const auto& last = state_.battle_path.back();
                        const int dx = std::abs(last.x - p.x);
                        const int dy = std::abs(last.y - p.y);
                        if (dx + dy == 1) {
                            state_.battle_path.push_back(p);
                        }
                    }
                } else if (ev.button.button == SDL_BUTTON_RIGHT) {
                    state_.battle_path.clear();
                }
            }
        }
        if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_RETURN) {
            SubmitBattle();
        }
    }
}

void GameApp::Update(float dt) {
    (void)dt;
    if (screen_ == Screen::Battle && state_.in_battle && !state_.battle_submitting &&
        !state_.battle_end_pending) {
        if (state_.battle.deadline_ms > 0 && static_cast<int64_t>(NowMs()) >= state_.battle.deadline_ms) {
            if (state_.battle_path.size() >= 2) {
                SubmitBattle();
            }
        }
    }
    if (screen_ == Screen::Battle && state_.battle_end_pending) {
        // auto return after display handled by user key
    }
}

void GameApp::DrawLogin() {
    DrawText("MMO 原生游戏客户端", 80, 40, C(226, 232, 240), 22);
    DrawText("直连 mmo_server（TCP + Protobuf），无需浏览器", 80, 72, C(148, 163, 184));

    const SDL_Color field_bg = active_field_ == 0 ? C(30, 58, 95) : C(15, 23, 42);
    DrawRect(80, 130, 500, 40, field_bg);
    DrawRect(80, 130, 500, 40, C(71, 85, 105), false);
    DrawText(("账号: " + account_).c_str(), 92, 140, C(226, 232, 240));

    const SDL_Color pwd_bg = active_field_ == 1 ? C(30, 58, 95) : C(15, 23, 42);
    DrawRect(80, 190, 500, 40, pwd_bg);
    DrawRect(80, 190, 500, 40, C(71, 85, 105), false);
    std::string masked(password_.size(), '*');
    DrawText(("密码: " + masked).c_str(), 92, 200, C(226, 232, 240));

    DrawText("Tab 切换字段 | Enter 连接/登录 | Esc 退出", 80, 250, C(148, 163, 184));
    const char* conn = session_.IsConnected() ? "已连接" : "未连接";
    DrawText(conn, 80, 280, session_.IsConnected() ? C(52, 211, 153) : C(248, 113, 113));

    DrawLogPanel(620, 40, 620, 720);
}

void GameApp::DrawHall() {
    const int tile = 44;
    const int gap = 4;
    const int step = tile + gap;
    const int ox = 80;
    const int oy = 80;

    const mmo::net::PlayerGridState my = state_.GetMyStateForRender();
    const int floor = my.has_floor() ? static_cast<int>(my.floor()) : 1;

    for (int y = 0; y < mmo::msg::kMapSize; ++y) {
        for (int x = 0; x < mmo::msg::kMapSize; ++x) {
            SDL_Color color = C(30, 41, 59);
            const mmo::net::MapObjectState* obj = MapObjAt(state_, x, y, floor);
            if (obj) {
                if (obj->type() == "wall") {
                    color = C(71, 85, 105);
                } else if (obj->type() == "monster") {
                    color = C(190, 60, 60);
                } else if (obj->type() == "key") {
                    color = C(250, 204, 21);
                } else if (obj->type() == "door_locked") {
                    color = C(120, 80, 40);
                } else if (obj->type() == "stair_up" || obj->type() == "stair_down") {
                    color = C(56, 189, 248);
                } else if (obj->type() == "bonfire") {
                    color = C(249, 115, 22);
                }
            }
            const int px = ox + x * step;
            const int py = oy + (mmo::msg::kMapSize - 1 - y) * step;
            DrawRect(px, py, tile, tile, color);
        }
    }

    for (const auto& p : state_.players) {
        const int pf = p.has_floor() ? static_cast<int>(p.floor()) : 1;
        if (pf != floor) {
            continue;
        }
        int px = static_cast<int>(p.x());
        int py = static_cast<int>(p.y());
        if (p.user_id() == state_.user_id && state_.pred_x >= 0) {
            px = state_.pred_x;
            py = state_.pred_y;
        }
        const int rx = ox + px * step + 10;
        const int ry = oy + (mmo::msg::kMapSize - 1 - py) * step + 10;
        const SDL_Color pc =
            p.user_id() == state_.user_id ? C(52, 211, 153) : C(96, 165, 250);
        DrawRect(rx, ry, 24, 24, pc);
    }

    std::ostringstream info;
    info << "昵称: " << (state_.player_name.empty() ? "(未设置)" : state_.player_name);
    info << "  |  WASD 移动  |  N 设置昵称(输入框在日志区用 name)  |  R 重置";
    DrawText(info.str().c_str(), 80, 20, C(226, 232, 240));

    DrawRect(620, 80, 400, 36, C(15, 23, 42));
    DrawText(("昵称输入: " + name_input_ + " (N提交)").c_str(), 628, 88, C(203, 213, 225), 14);

    int ly = 130;
    for (const auto& p : state_.players) {
        std::ostringstream line;
        line << (p.user_id() == state_.user_id ? "* " : "  ");
        line << (p.name().empty() ? std::to_string(p.user_id()) : p.name());
        line << " (" << p.x() << "," << p.y() << ") F" << (p.has_floor() ? p.floor() : 1);
        line << " HP" << p.hp();
        DrawText(line.str().c_str(), 620, ly, C(203, 213, 225), 14);
        ly += 20;
    }

    if (state_.defeated_locked) {
        DrawText("你已战败 — 按 R 重置角色", 80, 560, C(248, 113, 113), 18);
    }

    DrawLogPanel(620, 400, 620, 360);
}

void GameApp::DrawBattle() {
    const auto& b = state_.battle;
    const int cell = 52;
    const int gap = 6;
    const int step = cell + gap;
    const int ox = 80;
    const int oy = 120;
    const int bw = static_cast<int>(b.board_width);
    const int bh = static_cast<int>(b.board_height);

    static const SDL_Color orb_colors[] = {
        C(100, 100, 100), C(239, 68, 68),  C(34, 197, 94),  C(59, 130, 246),
        C(234, 179, 8),  C(168, 85, 247), C(236, 72, 153), C(45, 212, 191),
    };

    for (int y = 0; y < bh; ++y) {
        for (int x = 0; x < bw; ++x) {
            const size_t idx = static_cast<size_t>(y * bw + x);
            const uint32_t val =
                idx < b.board_orbs.size() ? b.board_orbs[idx] : 0;
            bool in_path = false;
            for (const auto& p : state_.battle_path) {
                if (p.x == x && p.y == y) {
                    in_path = true;
                    break;
                }
            }
            SDL_Color color = orb_colors[val % 8];
            if (in_path) {
                color = C(255, 255, 255);
            }
            DrawRect(ox + x * step, oy + y * step, cell, cell, color);
        }
    }

    const int64_t left_ms =
        b.deadline_ms > 0 ? std::max<int64_t>(0, b.deadline_ms - static_cast<int64_t>(NowMs())) : 0;
    std::ostringstream info;
    info << "怪物 " << b.monster_name << " HP " << b.monster_hp << "/" << b.monster_hp_max;
    info << "  |  你 HP " << b.player_hp << "/" << b.player_hp_max;
    info << "  |  剩余 " << (left_ms / 1000.0) << "s";
    DrawText(info.str().c_str(), 80, 40, C(226, 232, 240));
    DrawText("鼠标左键连线 | 右键清空 | Enter 提交 | Esc 结束", 80, 68, C(148, 163, 184));

    if (state_.battle_end_pending) {
        DrawRect(300, 300, 400, 120, C(17, 24, 39), true);
        DrawText(battle_end_text_.c_str(), 420, 340, C(250, 204, 21), 22);
        DrawText("按 Enter 返回地图", 380, 380, C(148, 163, 184));
    }

    DrawLogPanel(620, 40, 620, 720);
}

void GameApp::Render() {
    switch (screen_) {
        case Screen::Login:
            DrawLogin();
            break;
        case Screen::Hall:
            DrawHall();
            break;
        case Screen::Battle:
            DrawBattle();
            break;
    }
}

}  // namespace mmo::app
