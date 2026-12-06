#include "input.h"
#include <Qt>

InputManager::InputManager() {
    // Проверяем, подключен ли геймпад (DualShock 4, Xbox и др.) уже при запуске программы
    int count = 0;
    SDL_JoystickID* joysticks = SDL_GetGamepads(&count);
    if (joysticks && count > 0) {
        gamepad_ = SDL_OpenGamepad(joysticks[0]);
    }
    SDL_free(joysticks);
}

InputManager::~InputManager() {
    if (gamepad_) {
        SDL_CloseGamepad(gamepad_);
        gamepad_ = nullptr;
    }
}

void InputManager::pollSDLEvents() {
    // Принудительно обновляем состояние всех геймпадов в SDL3 перед чтением осей
    SDL_UpdateGamepads();

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_GAMEPAD_ADDED) {
            if (!gamepad_) {
                gamepad_ = SDL_OpenGamepad(event.gdevice.which);
                if (gamepad_ && onLog) {
                    onLog(QString("[SDL3] Gamepad connected: %1").arg(SDL_GetGamepadName(gamepad_)));
                }
            }
        } else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            if (gamepad_ && SDL_GetGamepadID(gamepad_) == event.gdevice.which) {
                SDL_CloseGamepad(gamepad_);
                gamepad_ = nullptr;
                if (onLog) {
                    onLog("[SDL3] Gamepad disconnected");
                }
            }
        }
    }
}

void InputManager::setKeyState(int qtKey, bool pressed) {
    switch (qtKey) {
    // Левый стик: WASD (английская) и ЦФЫВ (русская раскладка по Unicode)
    case Qt::Key_W:
    case 0x0426: keyW_ = pressed; break; // Ц (U+0426)

    case Qt::Key_S:
    case 0x042B: keyS_ = pressed; break; // Ы (U+042B)

    case Qt::Key_A:
    case 0x0424: keyA_ = pressed; break; // Ф (U+0424)

    case Qt::Key_D:
    case 0x0412: keyD_ = pressed; break; // В (U+0412)

    // Правый стик: Стрелки
    case Qt::Key_Up:    keyUp_ = pressed; break;
    case Qt::Key_Down:  keyDown_ = pressed; break;
    case Qt::Key_Left:  keyLeft_ = pressed; break;
    case Qt::Key_Right: keyRight_ = pressed; break;

    default: break;
    }
}

void InputManager::update(float dt, const AppSettings& settings) {
    pollSDLEvents();

    // Считываем оси с геймпада (если подключен)
    float padLX = 0.0f, padLY = 0.0f;
    float padRX = 0.0f, padRY = 0.0f;

    if (gamepad_) {
        auto normalizeAxis = [](Sint16 rawVal) -> float {
            float normalized = static_cast<float>(rawVal) / 32767.0f;
            if (std::abs(normalized) < DEADZONE) {
                return 0.0f;
            }
            return std::clamp(normalized, -1.0f, 1.0f);
        };

        padLX = normalizeAxis(SDL_GetGamepadAxis(gamepad_, SDL_GAMEPAD_AXIS_LEFTX));
        padLY = normalizeAxis(SDL_GetGamepadAxis(gamepad_, SDL_GAMEPAD_AXIS_LEFTY));
        padRX = normalizeAxis(SDL_GetGamepadAxis(gamepad_, SDL_GAMEPAD_AXIS_RIGHTX));
        padRY = normalizeAxis(SDL_GetGamepadAxis(gamepad_, SDL_GAMEPAD_AXIS_RIGHTY));
    }

    // Считываем нажатия с клавиатуры
    float keyLX = 0.0f, keyLY = 0.0f;
    float keyRX = 0.0f, keyRY = 0.0f;

    if (keyA_) keyLX -= 1.0f;
    if (keyD_) keyLX += 1.0f;
    if (keyW_) keyLY -= 1.0f;
    if (keyS_) keyLY += 1.0f;

    if (keyLeft_)  keyRX -= 1.0f;
    if (keyRight_) keyRX += 1.0f;
    if (keyUp_)    keyRY -= 1.0f;
    if (keyDown_)  keyRY += 1.0f;

    // Бесшовное объединение: берем активное устройство для каждого стика.
    // Если нажата клавиатура — берем её, если отпущена — сразу работает геймпад (и наоборот).
    float rawLX = (keyLX != 0.0f) ? keyLX : padLX;
    float rawLY = (keyLY != 0.0f) ? keyLY : padLY;
    float rawRX = (keyRX != 0.0f) ? keyRX : padRX;
    float rawRY = (keyRY != 0.0f) ? keyRY : padRY;

    // Обрезаем вектор по единичной окружности (чтобы по диагонали не было превышения > 1.0)
    auto clampToCircle = [](float& x, float& y) {
        float length = std::hypot(x, y);
        if (length > 1.0f) {
            x /= length;
            y /= length;
        }
    };
    clampToCircle(rawLX, rawLY);
    clampToCircle(rawRX, rawRY);

    // Применяем чувствительность (масштабируем максимальный радиус от 0% до 100%)
    float sensScale = static_cast<float>(settings.sensitivity) / 100.0f;
    targetState_.lx = rawLX * sensScale;
    targetState_.ly = rawLY * sensScale;
    targetState_.rx = rawRX * sensScale;
    targetState_.ry = rawRY * sensScale;

    // Применяем единую векторную динамику для левого и правого стиков
    applyDynamics(currentState_.lx, currentState_.ly, targetState_.lx, targetState_.ly, dt, settings.dynamics);
    applyDynamics(currentState_.rx, currentState_.ry, targetState_.rx, targetState_.ry, dt, settings.dynamics);
}

void InputManager::applyDynamics(float& curX, float& curY, float targetX, float targetY, float dt, int dynamics) const {
    float targetMag = std::hypot(targetX, targetY);

    // Мгновенный сброс в центр, если стик или клавиши полностью отпущены (безопасно для дрона)
    if (targetMag < 0.001f) {
        curX = 0.0f;
        curY = 0.0f;
        return;
    }

    // Если динамика выключена (0) — мгновенный переход в целевую точку
    if (dynamics <= 0) {
        curX = targetX;
        curY = targetY;
        return;
    }

    // Плавное 2D-перемещение от текущей точки к целевой (круговые вращения идут без провалов в центр)
    float speed = 20.0f / static_cast<float>(dynamics);
    float maxStep = speed * dt;

    float dx = targetX - curX;
    float dy = targetY - curY;
    float dist = std::hypot(dx, dy);

    if (dist <= maxStep) {
        curX = targetX;
        curY = targetY;
    } else {
        curX += (dx / dist) * maxStep;
        curY += (dy / dist) * maxStep;
    }
}

uint8_t InputManager::floatToByte(float val) const {
    // Переводит [-1.0 .. +1.0] в [0 .. 255], где 0.0 -> 127 (центр стика)
    float mapped = (val + 1.0f) * 127.5f;
    return static_cast<uint8_t>(std::clamp(std::round(mapped), 0.0f, 255.0f));
}

ControlPacket InputManager::buildPacket() const {
    ControlPacket pkt;
    pkt.type   = static_cast<uint8_t>(PacketType::DATA_STICKS);
    pkt.leftX  = floatToByte(currentState_.lx);
    pkt.leftY  = floatToByte(currentState_.ly);
    pkt.rightX = floatToByte(currentState_.rx);
    pkt.rightY = floatToByte(currentState_.ry);
    pkt.updateChecksum();
    return pkt;
}
