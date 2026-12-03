#pragma once

#include <cstdint>
#include <string>
#include <unistd.h>
#include <android/log.h>

#include "Memory.hpp"
#include <cstdio>

class GameData {
public:
    uintptr_t libUE4;
};

inline GameData Data;