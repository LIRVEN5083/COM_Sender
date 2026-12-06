#pragma once

#include "core.h"
#include <QApplication>
#include <memory>

class QtInit {
public:
    // Создает экземпляр QApplication
    QtInit(int& argc, char** argv);
    ~QtInit() = default;

    // Главный цикл
    int run();

    // Вспомогательный метод для вывода критических ошибок до запуска главного окна
    static void showCriticalError(const QString& title, const QString& message);

private:
    std::unique_ptr<QApplication> app_;
};
