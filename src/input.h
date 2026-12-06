#pragma once

#include "core.h"

class InputManager {
public:
    InputManager();
    ~InputManager();

    // Обновляет физику стиков, опрашивает события SDL3 и применяет чувствительность/динамику.
    // dt — время в секундах, прошедшее с предыдущего кадра/тика.
    void update(float dt, const AppSettings& settings);

    // Принимает события нажатия и отпускания клавиш клавиатуры из окна Qt
    void setKeyState(int qtKey, bool pressed);

    // Возвращает нормализованные координаты стиков (-1.0 .. +1.0) для отрисовки в UI
    StickState getNormalizedState() const { return currentState_; }

    // Упаковывает текущее состояние стиков в готовый 8-байтный бинарный пакет
    ControlPacket buildPacket() const;

    // Коллбэк для отправки сообщений в терминал интерфейса без привязки к виджетам Qt
    std::function<void(const QString&)> onLog;

private:
    SDL_Gamepad* gamepad_ = nullptr;

    StickState currentState_{}; // Сглаженные координаты (идут на отрисовку)
    StickState targetState_{};  // Целевые координаты от устройств ввода

    // Состояние клавиш клавиатуры: WASD (левый стик) и Стрелки (правый стик)
    bool keyW_ = false, keyA_ = false, keyS_ = false, keyD_ = false;
    bool keyUp_ = false, keyLeft_ = false, keyDown_ = false, keyRight_ = false;

    // Мертвая зона аналоговых стиков (8%)
    static constexpr float DEADZONE = 0.08f;

    void pollSDLEvents();
    void applyDynamics(float& curX, float& curY, float targetX, float targetY, float dt, int dynamics) const;
    uint8_t floatToByte(float val) const;
};
