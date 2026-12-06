#include "Qtinit.h"
#include <QMessageBox>
#include <QStyleFactory>
#include <QIcon>

QtInit::QtInit(int& argc, char** argv) {
    app_ = std::make_unique<QApplication>(argc, argv);
    app_->setApplicationName("COM_Sender");
    app_->setApplicationVersion("1.0");
    app_->setStyle(QStyleFactory::create("Fusion"));
    app_->setWindowIcon(QIcon(":/resources/COM_Sender.png"));
}

int QtInit::run() {
    return app_->exec();
}

void QtInit::showCriticalError(const QString& title, const QString& message) {
    QMessageBox::critical(nullptr, title, message);
}
