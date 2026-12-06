#pragma once

#include <cstdint>
#include <cmath>
#include <algorithm>
#include <functional>

#include <QString>
#include <QByteArray>
#include <SDL3/SDL.h>

// константы бинарного протокола
namespace Protocol {
    constexpr uint8_t HEADER_1     = 0x55; // Первый стартовый байт
    constexpr uint8_t HEADER_2     = 0xAA; // Второй стартовый байт (защита)
    constexpr uint8_t STICK_CENTER = 127;  // Stick 0..255
    constexpr size_t  PACKET_SIZE  = 8;    // Размер пакета
    constexpr uint16_t NRF_MIN_MHZ   = 2400;
    constexpr uint16_t NRF_MAX_MHZ   = 2525;
}

// Коннект комманды
enum class PacketType : uint8_t {
    // Системные команды связи
    CMD_PING        = 0x01, // пинг ПК
    CMD_PONG        = 0x02, // Ответ от контроллера
    CMD_SET_FREQ    = 0x03, // Частота

    // Пакеты с данными
    DATA_STICKS     = 0x10  // координаты двух стиков (4 байта)
};

#pragma pack(push, 1)
struct ControlPacket {
    uint8_t header1  = Protocol::HEADER_1;                           // Байт 0: 0x55
    uint8_t header2  = Protocol::HEADER_2;                           // Байт 1: 0xAA
    uint8_t type     = static_cast<uint8_t>(PacketType::DATA_STICKS);// Байт 2: Команда или тип данных
    uint8_t leftX    = Protocol::STICK_CENTER;                       // Байт 3: Левый стик X (0..255)
    uint8_t leftY    = Protocol::STICK_CENTER;                       // Байт 4: Левый стик Y (0..255)
    uint8_t rightX   = Protocol::STICK_CENTER;                       // Байт 5: Правый стик X (0..255)
    uint8_t rightY   = Protocol::STICK_CENTER;                       // Байт 6: Правый стик Y (0..255)
    uint8_t checksum = 0;                                            // Байт 7: Контрольная сумма XOR

    // Вычисляет XOR
    void updateChecksum() {
        checksum = header1 ^ header2 ^ type ^ leftX ^ leftY ^ rightX ^ rightY;
    }

    // Проверяет целостность пакета при приеме на ПК
    bool isValid() const {
        uint8_t expected = header1 ^ header2 ^ type ^ leftX ^ leftY ^ rightX ^ rightY;
        return (header1 == Protocol::HEADER_1) &&
               (header2 == Protocol::HEADER_2) &&
               (checksum == expected);
    }

    // Удобный хелпер для проверки типа пакета без ручного приведения типов
    PacketType getType() const {
        return static_cast<PacketType>(type);
    }

    // Превращает структуру в готовый массив байт для отправки в Serial-порт
    QByteArray toByteArray() const {
        return QByteArray(reinterpret_cast<const char*>(this), sizeof(ControlPacket));
    }

    // Готовый системный пакет PING
    static ControlPacket makePing() {
        ControlPacket pkt;
        pkt.type = static_cast<uint8_t>(PacketType::CMD_PING);
        pkt.leftX = pkt.leftY = pkt.rightX = pkt.rightY = 0;
        pkt.updateChecksum();
        return pkt;
    }

    // Готовый системный пакет PONG
    static ControlPacket makePong() {
        ControlPacket pkt;
        pkt.type = static_cast<uint8_t>(PacketType::CMD_PONG);
        pkt.leftX = pkt.leftY = pkt.rightX = pkt.rightY = 0;
        pkt.updateChecksum();
        return pkt;
    }

    static ControlPacket makeSetFreq(uint16_t freqMHz) {
        uint16_t clamped = std::clamp(freqMHz, Protocol::NRF_MIN_MHZ, Protocol::NRF_MAX_MHZ);
        uint8_t channel = static_cast<uint8_t>(clamped - Protocol::NRF_MIN_MHZ); // Канал 0..125

        ControlPacket pkt;
        pkt.type   = static_cast<uint8_t>(PacketType::CMD_SET_FREQ);
        pkt.leftX  = static_cast<uint8_t>(clamped & 0xFF);        // Младший байт частоты (МГц)
        pkt.leftY  = static_cast<uint8_t>((clamped >> 8) & 0xFF); // Старший байт частоты (МГц)
        pkt.rightX = channel;                                     // Готовый номер канала nRF24 (0..125)
        pkt.rightY = 0;
        pkt.updateChecksum();
        return pkt;
    }
};
#pragma pack(pop)

static_assert(sizeof(ControlPacket) == Protocol::PACKET_SIZE, "ControlPacket must be exactly 8 bytes!");

// Настройки
struct AppSettings {
    int sensitivity  = 100;  // Чувствительность (0..100%)
    int dynamics     = 20;   // Динамика (0..100)
    int radioFreqMHz = 2476; // Частота радиоэфира nRF24L01 в МГц (2400..2525)
};

// Стейт стика
struct StickState {
    float lx = 0.0f;
    float ly = 0.0f;
    float rx = 0.0f;
    float ry = 0.0f;
};
