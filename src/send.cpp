#include "send.h"

PacketSender::PacketSender(QObject* parent) : QObject(parent) {
    serial_ = new QSerialPort(this);
    stateTimer_ = new QTimer(this);
    stateTimer_->setSingleShot(true);

    retryTimer_ = new QTimer(this);
    retryTimer_->setSingleShot(true);

    connect(serial_, &QSerialPort::readyRead, this, &PacketSender::onReadyRead);
    connect(serial_, &QSerialPort::errorOccurred, this, &PacketSender::onSerialError);
    connect(retryTimer_, &QTimer::timeout, this, &PacketSender::startSearch);
}

PacketSender::~PacketSender() {
    stop();
}

void PacketSender::log(const QString& msg) {
    if (onLog) {
        onLog(msg);
    }
}

void PacketSender::stop() {
    stateTimer_->stop();
    retryTimer_->stop();
    closeCurrentPort();
    state_ = ConnState::Idle;
}

void PacketSender::closeCurrentPort() {
    if (serial_->isOpen()) {
        serial_->close();
    }
    rxBuffer_.clear();
}

void PacketSender::startSearch() {
    stateTimer_->stop();
    retryTimer_->stop();
    closeCurrentPort();

    state_ = ConnState::Searching;
    candidatePorts_.clear();
    currentPortIndex_ = 0;

    log("[SERIAL] Scanning COM ports for Arduino Nano...");

    const auto allPorts = QSerialPortInfo::availablePorts();
    if (allPorts.isEmpty()) {
        log("[SERIAL] No COM ports found in system.");
        scheduleRetrySearch();
        return;
    }

    // Выводим в лог абсолютно все порты, которые видит система
    for (const QSerialPortInfo& info : allPorts) {
        QString desc = info.description().isEmpty() ? "Unknown Device" : info.description();
        QString mfg  = info.manufacturer().isEmpty() ? "" : QString(" [%1]").arg(info.manufacturer());
        log(QString("[SERIAL] Found port: %1 — %2%3").arg(info.portName(), desc, mfg));
    }

    // Отбираем кандидатов
    for (const QSerialPortInfo& info : allPorts) {
        QString desc = info.description();
        bool looksLikeArduino = desc.contains("CH340", Qt::CaseInsensitive) ||
                                desc.contains("USB", Qt::CaseInsensitive) ||
                                desc.contains("Arduino", Qt::CaseInsensitive) ||
                                desc.contains("FT232", Qt::CaseInsensitive) ||
                                desc.contains("Serial", Qt::CaseInsensitive) ||
                                info.portName().contains("USB", Qt::CaseInsensitive) ||
                                info.portName().contains("ACM", Qt::CaseInsensitive);

        if (looksLikeArduino) {
            candidatePorts_.append(info);
        }
    }

    // Если фильтр ничего не отобрал — проверяем все найденные порты подряд
    if (candidatePorts_.isEmpty()) {
        candidatePorts_ = allPorts;
    }

    // Запускаем перебор асинхронно через очередь событий Qt
    QTimer::singleShot(0, this, &PacketSender::tryNextPort);
}

void PacketSender::tryNextPort() {
    closeCurrentPort();
    serial_->clearError(); // Обязательно сбрасываем флаг прошлой ошибки QSerialPort!

    if (currentPortIndex_ >= candidatePorts_.size()) {
        log("[SERIAL] Arduino Nano not connected or did not respond to PING.");
        scheduleRetrySearch();
        return;
    }

    const QSerialPortInfo& portInfo = candidatePorts_[currentPortIndex_++];
    log(QString("[SERIAL] Trying to connect to %1 (115200 baud)...").arg(portInfo.portName()));

    serial_->setPort(portInfo);
    serial_->setBaudRate(QSerialPort::Baud115200);
    serial_->setDataBits(QSerialPort::Data8);
    serial_->setParity(QSerialPort::NoParity);
    serial_->setStopBits(QSerialPort::OneStop);
    serial_->setFlowControl(QSerialPort::NoFlowControl);

    if (!serial_->open(QIODevice::ReadWrite)) {
        log(QString("[SERIAL] Failed to open %1: %2").arg(portInfo.portName(), serial_->errorString()));
        // Переходим к следующему порту через очередь событий (без глубокой рекурсии)
        QTimer::singleShot(10, this, &PacketSender::tryNextPort);
        return;
    }

    // При открытии порта Arduino Nano перезагружается (DTR reset).
    // Ждем 2000 мс, пока загрузится скетч, прежде чем слать PING.
    state_ = ConnState::WaitingBoot;
    log(QString("[SERIAL] Port %1 opened. Waiting 2.0s for Arduino bootloader...").arg(portInfo.portName()));

    stateTimer_->disconnect();
    connect(stateTimer_, &QTimer::timeout, this, &PacketSender::onBootDelayFinished);
    stateTimer_->start(2000);
}

void PacketSender::onBootDelayFinished() {
    if (state_ != ConnState::WaitingBoot || !serial_->isOpen()) return;

    rxBuffer_.clear();
    state_ = ConnState::WaitingPong;
    sendPing();

    // Ждем ответ PONG в течение 1000 мс
    stateTimer_->disconnect();
    connect(stateTimer_, &QTimer::timeout, this, &PacketSender::onPingTimeout);
    stateTimer_->start(1000);
}

void PacketSender::sendPing() {
    if (!serial_->isOpen()) return;

    ControlPacket pingPkt = ControlPacket::makePing();
    serial_->write(pingPkt.toByteArray());
    serial_->flush();

    log(QString("[TX PING] -> %1: %2").arg(serial_->portName(), formatPacketHex(pingPkt)));
}

void PacketSender::onPingTimeout() {
    if (state_ == ConnState::WaitingPong) {
        log(QString("[SERIAL] Timeout: No PONG response from %1.").arg(serial_->portName()));
        tryNextPort(); // Пробуем следующий порт из списка
    }
}

void PacketSender::onReadyRead() {
    rxBuffer_.append(serial_->readAll());

    // Ищем в буфере валидный 8-байтный пакет с заголовком 0x55 0xAA
    while (rxBuffer_.size() >= static_cast<int>(Protocol::PACKET_SIZE)) {
        if (static_cast<uint8_t>(rxBuffer_[0]) != Protocol::HEADER_1 ||
            static_cast<uint8_t>(rxBuffer_[1]) != Protocol::HEADER_2) {
            rxBuffer_.remove(0, 1); // Сдвигаемся на 1 байт, если в начале мусор
            continue;
        }

        ControlPacket incoming;
        std::memcpy(&incoming, rxBuffer_.constData(), Protocol::PACKET_SIZE);
        rxBuffer_.remove(0, Protocol::PACKET_SIZE);

        if (incoming.isValid() && incoming.getType() == PacketType::CMD_PONG) {
            if (state_ == ConnState::WaitingPong) {
                stateTimer_->stop();
                state_ = ConnState::Connected;
                log(QString("[RX PONG] <- %1: %2").arg(serial_->portName(), formatPacketHex(incoming)));
                log(QString("[CONNECTED] Arduino Nano linked on %1! Data transmission active.").arg(serial_->portName()));
            }
        }
    }
}

void PacketSender::onSerialError(QSerialPort::SerialPortError error) {
    if (error == QSerialPort::NoError || state_ == ConnState::Searching) {
        return;
    }

    // Срабатывает ТОЛЬКО если кабель выдернули уже во время активного соединения или ожидания ответа
    if (error == QSerialPort::ResourceError || error == QSerialPort::DeviceNotFoundError) {
        if (state_ == ConnState::Connected || state_ == ConnState::WaitingPong || state_ == ConnState::WaitingBoot) {
            log(QString("[ERROR] Connection lost on %1 (%2)!").arg(serial_->portName(), serial_->errorString()));
            stateTimer_->stop();
            closeCurrentPort();
            scheduleRetrySearch();
        }
    }
}

void PacketSender::scheduleRetrySearch() {
    state_ = ConnState::Idle;
    log("[SERIAL] Retrying port scan in 2.5 seconds...");
    retryTimer_->start(2500);
}

void PacketSender::sendPacket(const ControlPacket& packet) {
    if (state_ != ConnState::Connected || !serial_->isOpen()) {
        return;
    }

    serial_->write(packet.toByteArray());

    if (++txLogThrottle_ >= 30) { // Раз в 0.5 сек при 60 Гц опроса
        txLogThrottle_ = 0;
        log(QString("[TX DATA] %1 | L:(%2,%3) R:(%4,%5)")
            .arg(formatPacketHex(packet))
            .arg(packet.leftX, 3).arg(packet.leftY, 3)
            .arg(packet.rightX, 3).arg(packet.rightY, 3));
    }
}

void PacketSender::sendRadioFrequency(uint16_t freqMHz) {
    if (state_ != ConnState::Connected || !serial_->isOpen()) {
        return;
    }

    ControlPacket freqPkt = ControlPacket::makeSetFreq(freqMHz);
    serial_->write(freqPkt.toByteArray());
    serial_->flush();

    uint8_t ch = static_cast<uint8_t>(freqMHz - Protocol::NRF_MIN_MHZ);
    log(QString("[TX RADIO] Set nRF24L01 -> %1 MHz (CH %2): %3")
        .arg(freqMHz).arg(ch).arg(formatPacketHex(freqPkt)));
}

QString PacketSender::formatPacketHex(const ControlPacket& pkt) const {
    return QString("%1 %2 | %3 | %4 %5 %6 %7 | CRC:%8")
        .arg(pkt.header1,  2, 16, QChar('0'))
        .arg(pkt.header2,  2, 16, QChar('0'))
        .arg(pkt.type,     2, 16, QChar('0'))
        .arg(pkt.leftX,    2, 16, QChar('0'))
        .arg(pkt.leftY,    2, 16, QChar('0'))
        .arg(pkt.rightX,   2, 16, QChar('0'))
        .arg(pkt.rightY,   2, 16, QChar('0'))
        .arg(pkt.checksum, 2, 16, QChar('0'))
        .toUpper();
}
