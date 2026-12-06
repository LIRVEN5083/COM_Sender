#include "core.h"
#include "Qtinit.h"
#include "SDLinit.h"
#include <QMessageBox>

int main(int argc, char *argv[]) {
    // Инициализация ядра Qt
    QtInit qtApp(argc, argv);

    // Инициализация ядра SDL
    QString sdlError;
    if (!SDLInit::init(sdlError)) {
        QtInit::showCriticalError("[ERROR] SDL3", sdlError);
        return -1;
    }

    // Проверка инициализации
    QMessageBox::information(
        nullptr,
        "Initialization Check",
        "QtInit and SDLInit have been successfully launched!"
    );

    // Очистка ресурсов SDL
    SDLInit::shutdown();
    return 0;
}
