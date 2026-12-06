#include "interface.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QKeyEvent>
#include <QDateTime>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// TODO: Отрисовка стиков

SticksWidget::SticksWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(440, 280);
}

void SticksWidget::setStickState(const StickState& state) {
    state_ = state;
    update(); // Запускает перерисовку
}

void SticksWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // Темный фон области стиков
    p.fillRect(rect(), QColor(26, 26, 30));

    float w = static_cast<float>(width());
    float h = static_cast<float>(height());
    float radius = std::min(w * 0.21f, h * 0.38f);

    QPointF leftCenter(w * 0.27f, h * 0.50f);
    QPointF rightCenter(w * 0.73f, h * 0.50f);

    drawSingleStick(p, leftCenter, radius, state_.lx, state_.ly, "LEFT STICK (WASD)");
    drawSingleStick(p, rightCenter, radius, state_.rx, state_.ry, "RIGHT STICK (ARROWS)");
}

void SticksWidget::drawSingleStick(QPainter& p, QPointF center, float radius, float x, float y, const QString& label) {
    // Внешняя окружность (граница максимального отклонения)
    p.setPen(QPen(QColor(110, 110, 120), 2));
    p.setBrush(QColor(38, 38, 44));
    p.drawEllipse(center, radius, radius);

    // Осевое перекрестие (нулевые оси X и Y)
    p.setPen(QPen(QColor(68, 68, 78), 1, Qt::DashLine));
    p.drawLine(QPointF(center.x() - radius, center.y()), QPointF(center.x() + radius, center.y()));
    p.drawLine(QPointF(center.x(), center.y() - radius), QPointF(center.x(), center.y() + radius));

    // Вычисляем экранную координату точки стика
    QPointF stickPos(center.x() + x * radius, center.y() + y * radius);

    // Вектор отклонения от центра к точке
    p.setPen(QPen(QColor(0, 185, 255), 2));
    p.drawLine(center, stickPos);

    // Сама точка положения стика
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 220, 255));
    p.drawEllipse(stickPos, 7, 7);

    // Подпись под кругом и текущие значения в байтах (0..255)
    uint8_t byteX = static_cast<uint8_t>(std::clamp(std::round((x + 1.0f) * 127.5f), 0.0f, 255.0f));
    uint8_t byteY = static_cast<uint8_t>(std::clamp(std::round((y + 1.0f) * 127.5f), 0.0f, 255.0f));
    QString fullText = QString("%1\nX: %2  |  Y: %3").arg(label).arg(byteX, 3).arg(byteY, 3);

    p.setPen(QColor(190, 190, 200));
    p.drawText(QRectF(center.x() - radius, center.y() + radius + 8, radius * 2, 40),
               Qt::AlignCenter, fullText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// TODO: Главное окно

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("COM_Sender — Arduino Nano Controller");
    resize(1000, 600);

    // Окно всегда держит фокус для перехвата клавиш, даже если крутили ползунки
    setFocusPolicy(Qt::StrongFocus);

    setupUI();

    // Подключаем вывод логов из модулей ввода и отправки в терминал
    inputManager_.onLog = [this](const QString& msg) {
        appendLog(msg);
    };
    packetSender_.onLog = [this](const QString& msg) {
        appendLog(msg);
    };

    appendLog("[SYSTEM] Interface and modules initialized.");
    appendLog("[INPUT] Ready: Use WASD / Arrows or Gamepad (DualShock / Xbox).");

    // Запускаем автоматический поиск Arduino Nano по COM-портам
    packetSender_.startSearch();

    // Запускаем главный цикл опроса, отрисовки и отправки по таймеру
    deltaTimer_.start();
    loopTimer_ = new QTimer(this);
    connect(loopTimer_, &QTimer::timeout, this, &MainWindow::onTick);
    loopTimer_->start(16);
}

void MainWindow::setupUI() {
    auto* central = new QWidget(this);
    setCentralWidget(central);

    auto* mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(6, 6, 6, 6);
    mainLayout->setSpacing(6);

    // ЛЕВОЕ ПРОСТРАНСТВО: ВСТРОЕННЫЙ ТЕРМИНАЛ + КНОПКИ УПРАВЛЕНИЯ СВЯЗЬЮ
    auto* leftPanel = new QVBoxLayout();
    leftPanel->setSpacing(0);

    auto* logTopBar = new QWidget();
    logTopBar->setStyleSheet(
        "background-color: #1c1c20;"
        "border: 1px solid #333;"
        "border-bottom: none;"
    );
    auto* logTopLayout = new QHBoxLayout(logTopBar);
    logTopLayout->setContentsMargins(8, 4, 6, 4);

    auto* logHeader = new QLabel("TERMINAL / LOG");
    logHeader->setStyleSheet("font-weight: bold; color: #00dcff; border: none;");

    QString btnStyle =
        "QPushButton {"
        "  background-color: #28282e;"
        "  color: #dcdce0;"
        "  border: 1px solid #444;"
        "  padding: 3px 8px;"
        "  font-weight: bold;"
        "  font-size: 11px;"
        "}"
        "QPushButton:hover { background-color: #34343c; border-color: #00dcff; }"
        "QPushButton:pressed { background-color: #1e1e24; }";

    pingBtn_ = new QPushButton("PING");
    pingBtn_->setFocusPolicy(Qt::NoFocus);
    pingBtn_->setStyleSheet(btnStyle);
    connect(pingBtn_, &QPushButton::clicked, this, [this]() {
        packetSender_.sendPing();
    });

    rescanBtn_ = new QPushButton("RESCAN");
    rescanBtn_->setFocusPolicy(Qt::NoFocus);
    rescanBtn_->setStyleSheet(btnStyle);
    connect(rescanBtn_, &QPushButton::clicked, this, [this]() {
        appendLog("[USER] Manual port rescan triggered.");
        packetSender_.startSearch();
    });

    logTopLayout->addWidget(logHeader);
    logTopLayout->addStretch();
    logTopLayout->addWidget(pingBtn_);
    logTopLayout->addWidget(rescanBtn_);

    logConsole_ = new QPlainTextEdit();
    logConsole_->setReadOnly(true);
    logConsole_->setMaximumBlockCount(500);
    logConsole_->setFocusPolicy(Qt::NoFocus); // Не забирает фокус клавиатуры у окна
    logConsole_->setStyleSheet(
        "QPlainTextEdit {"
        "  background-color: #121215;"
        "  color: #00ff66;"
        "  font-family: 'Consolas', 'Courier New', monospace;"
        "  font-size: 12px;"
        "  border: 1px solid #333;"
        "}"
    );

    leftPanel->addWidget(logTopBar);
    leftPanel->addWidget(logConsole_);
    mainLayout->addLayout(leftPanel, 38); // Левая часть занимает ~38% ширины

    // ПРАВОЕ ПРОСТРАНСТВО: 3 ПОЛЗУНКА СВЕРХУ + КРУГИ СТИКОВ
    auto* rightPanel = new QVBoxLayout();
    rightPanel->setSpacing(6);

    auto* controlsContainer = new QWidget();
    controlsContainer->setStyleSheet("background-color: #1c1c20; border: 1px solid #333;");
    auto* controlsGrid = new QGridLayout(controlsContainer);
    controlsGrid->setContentsMargins(10, 8, 10, 8);

    // Хелпер для создания строки: Название + Ползунок + Окошко ввода числа
    auto createSliderRow = [&](int row, const QString& name, int minVal, int maxVal, int initVal,
                               QSlider*& slider, QSpinBox*& spin) {
        auto* lbl = new QLabel(name);
        lbl->setStyleSheet("border: none; color: #dcdce0; font-weight: bold;");

        slider = new QSlider(Qt::Horizontal);
        slider->setRange(minVal, maxVal);
        slider->setValue(initVal);
        slider->setFocusPolicy(Qt::NoFocus);
        slider->setStyleSheet("border: none;");

        spin = new QSpinBox();
        spin->setRange(minVal, maxVal);
        spin->setValue(initVal);
        spin->setFixedWidth(72);
        spin->setStyleSheet("background-color: #28282e; color: #ffffff; border: 1px solid #444; padding: 2px;");

        // Синхронизация ползунка и окошка ввода в обе стороны
        connect(slider, &QSlider::valueChanged, spin, &QSpinBox::setValue);
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), slider, &QSlider::setValue);

        controlsGrid->addWidget(lbl, row, 0);
        controlsGrid->addWidget(slider, row, 1);
        controlsGrid->addWidget(spin, row, 2);
    };

    createSliderRow(0, "Sensitivity (%):", 0, 100, settings_.sensitivity, sensSlider_, sensSpin_);
    createSliderRow(1, "Dynamics (0 = OFF):", 0, 100, settings_.dynamics, dynSlider_, dynSpin_);
    createSliderRow(2, "nRF24 Freq (MHz):", Protocol::NRF_MIN_MHZ, Protocol::NRF_MAX_MHZ,
                    settings_.radioFreqMHz, freqSlider_, freqSpin_);

    // Привязываем изменение значений к структуре настроек
    connect(sensSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int val) {
        settings_.sensitivity = val;
    });
    connect(dynSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int val) {
        settings_.dynamics = val;
    });
    // Коннект смены несущей частоты радиомодуля nRF24L01
    connect(freqSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int val) {
        settings_.radioFreqMHz = val;
        int channel = val - Protocol::NRF_MIN_MHZ;
        appendLog(QString("[RADIO] Frequency set to %1 MHz (nRF24 CH %2)").arg(val).arg(channel));
        packetSender_.sendRadioFrequency(static_cast<uint16_t>(val));
    });

    sticksWidget_ = new SticksWidget();

    rightPanel->addWidget(controlsContainer);
    rightPanel->addWidget(sticksWidget_, 1);
    mainLayout->addLayout(rightPanel, 62); // Правая часть занимает ~62% ширины
}

void MainWindow::appendLog(const QString& text) {
    QString timeStr = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    logConsole_->appendPlainText(QString("[%1] %2").arg(timeStr, text));
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
    // Возвращаем фокус главному окну после редактирования чисел в SpinBox
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Escape) {
        setFocus();
    }

    if (!event->isAutoRepeat()) {
        inputManager_.setKeyState(event->key(), true);
    }
    QMainWindow::keyPressEvent(event);
}

void MainWindow::keyReleaseEvent(QKeyEvent* event) {
    if (!event->isAutoRepeat()) {
        inputManager_.setKeyState(event->key(), false);
    }
    QMainWindow::keyReleaseEvent(event);
}

void MainWindow::onTick() {
    float dt = deltaTimer_.restart() / 1000.0f;
    if (dt > 0.1f) dt = 0.1f;

    // Обновляем физику ввода и динамику стиков
    inputManager_.update(dt, settings_);

    // Перерисовываем положение точек в кругах
    sticksWidget_->setStickState(inputManager_.getNormalizedState());

    // Собираем бинарный пакет и отдаем в PacketSender
    ControlPacket pkt = inputManager_.buildPacket();
    packetSender_.sendPacket(pkt);
}
