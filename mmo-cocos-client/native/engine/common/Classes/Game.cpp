#include "Game.h"

#include "cocos/bindings/jswrapper/SeApi.h"

#ifndef GAME_NAME
#define GAME_NAME "MMO Game"
#endif

#ifndef SCRIPT_XXTEAKEY
#define SCRIPT_XXTEAKEY ""
#endif

extern bool jsb_register_mmo_tcp(se::Object*);

Game::Game() = default;

int Game::init() {
    _windowInfo.title = GAME_NAME;

#if CC_DEBUG
    _debuggerInfo.enabled = true;
#else
    _debuggerInfo.enabled = false;
#endif
    _debuggerInfo.port = 6086;
    _debuggerInfo.address = "0.0.0.0";
    _debuggerInfo.pauseOnStart = false;

    _xxteaKey = SCRIPT_XXTEAKEY;

    se::ScriptEngine::getInstance()->addRegisterCallback(jsb_register_mmo_tcp);

    BaseGame::init();
    return 0;
}

void Game::onPause() { BaseGame::onPause(); }

void Game::onResume() { BaseGame::onResume(); }

void Game::onClose() { BaseGame::onClose(); }

CC_REGISTER_APPLICATION(Game);
