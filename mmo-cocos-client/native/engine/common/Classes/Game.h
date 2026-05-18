#pragma once

#include "cocos/cocos.h"

class Game : public cc::BaseGame {
public:
    Game();
    int init() override;
    void onPause() override;
    void onResume() override;
    void onClose() override;
};
