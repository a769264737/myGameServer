#pragma once

#include <memory>

#include "net/proactor/proactor.h"

std::unique_ptr<IProactor> CreatePlatformProactor();
