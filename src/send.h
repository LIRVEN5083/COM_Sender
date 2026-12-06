#pragma once

#include "core.h"
#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTimer>
#include <QByteArray>

class PacketSender : public QObject {
    Q_OBJECT
public:
    explicit PacketSender(QObject* parent = nullptr);
    ~PacketSender() override;

    // Запускает (или перезапускает заново) цикл автопоиска Arduino Nano по всем портам
    void startSearch();

    // Принудительно разрывает соединение и останавливает поиск
    void stop();

    // Отправка рабочего пакета со стиками (идет только если коннект подтвержден через PONG)
    void sendPacket(const ControlPacket& packet);

    void sendRadioFrequency(uint16_t freqMHz);

    // Ручная отправка PING
    void sendPing();

    bool isConnected() const { return state_ == ConnState::Connected; }

    // Коллбэк для вывода всех этапов поиска и ошибок в левый терминал
    std::function<void(const QString&)> onLog;

private slots:
    void tryNextPort();
    void onBootDelayFinished();
    void onPingTimeout();
    void onReadyRead();
    void onSerialError(QSerialPort::SerialPortError error);

private:
    // Статус подключения
    enum class ConnState {
        Idle,           // Остановлен
        Searching,      // Перебор доступных COM-портов
        WaitingBoot,    // Порт открыт, ждем 2 сек перезагрузки Arduino Nano
        WaitingPong,    // PING отправлен, ждем ответ PONG от контроллера
        Connected       // Связь установлена, идет передача данных
    };

    QSerialPort* serial_ = nullptr;
    QTimer* stateTimer_ = nullptr;
    QTimer* retryTimer_ = nullptr;

    ConnState state_ = ConnState::Idle;
    QList<QSerialPortInfo> candidatePorts_;
    int currentPortIndex_ = 0;

    QByteArray rxBuffer_;
    int txLogThrottle_ = 0;

    void log(const QString& msg);
    void closeCurrentPort();
    void scheduleRetrySearch();
    QString formatPacketHex(const ControlPacket& pkt) const;
};
