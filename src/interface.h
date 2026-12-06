#pragma once

#include "core.h"
#include "input.h"
#include "send.h"
#include <QMainWindow>
#include <QWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QElapsedTimer>

// Кастомный виджет для отрисовки двух кругов стиков и векторов отклонения
class SticksWidget : public QWidget {
    Q_OBJECT
public:
    explicit SticksWidget(QWidget* parent = nullptr);
    void setStickState(const StickState& state);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    StickState state_;
    void drawSingleStick(QPainter& p, QPointF center, float radius, float x, float y, const QString& label);
};

// Главное окно программы (терминал слева, ползунки и стики справа)
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

    // Вывод строки с таймкодом в левый терминал
    void appendLog(const QString& text);

protected:
    // Перехват клавиш клавиатуры (WASD / ЦФЫВ / Стрелки) для передачи в InputManager
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private slots:
    void onTick();

private:
    AppSettings settings_;
    InputManager inputManager_;
    PacketSender packetSender_;

    QPlainTextEdit* logConsole_ = nullptr;
    QPushButton* rescanBtn_     = nullptr;
    QPushButton* pingBtn_       = nullptr;
    SticksWidget* sticksWidget_ = nullptr;

    QSlider *sensSlider_ = nullptr, *dynSlider_ = nullptr, *freqSlider_ = nullptr;
    QSpinBox *sensSpin_ = nullptr, *dynSpin_ = nullptr, *freqSpin_ = nullptr;

    QTimer* loopTimer_ = nullptr;
    QElapsedTimer deltaTimer_;

    void setupUI();
};
