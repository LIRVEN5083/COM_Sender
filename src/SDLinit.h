#pragma once

#include "core.h"

class SDLInit {
public:
    // Инициализирует подсистему геймпадов и событий SDL3
    static bool init(QString& errorOut);

    // Освобождение ресурсов
    static void shutdown();
};
