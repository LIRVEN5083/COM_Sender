#include "Qtinit.h"
#include "SDLinit.h"
#include "interface.h"

int main(int argc, char *argv[]) {
    QtInit qtApp(argc, argv);

    QString sdlError;
    if (!SDLInit::init(sdlError)) {
        QtInit::showCriticalError("SDL3 Initialization Error", sdlError);
        return -1;
    }

    MainWindow window;
    window.show();

    int exitCode = qtApp.run();

    SDLInit::shutdown();
    return exitCode;
}
