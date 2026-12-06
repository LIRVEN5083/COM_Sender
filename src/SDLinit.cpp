#include "SDLinit.h"

bool SDLInit::init(QString& errorOut) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");

    if (!SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)) {
        errorOut = QString("[ERROR] failed to init SDL3: %1").arg(SDL_GetError());
        return false;
    }

    SDL_SetEventEnabled(SDL_EVENT_KEY_DOWN, true);
    SDL_SetEventEnabled(SDL_EVENT_KEY_UP, true);

    return true;
}

void SDLInit::shutdown() {
    SDL_Quit();
}
