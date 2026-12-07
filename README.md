# COM_Sender

A cross-platform desktop application (Windows / Linux) for capturing gamepad or keyboard inputs and transmitting control packets to an **Arduino Nano v3** microcontroller for subsequent radio transmission via an **nRF24L01** module.

**COM_Sender** packs dual-stick coordinates (X and Y axes) into a compact 8-byte binary packet and streams it over UART with low latency.

---

## Application Interface

<img width="997" height="627" alt="Screenshot_COMS" src="https://github.com/user-attachments/assets/f5975203-f054-457e-9b96-bc64cc70cf0d" />

### Key UI Components

* **Left Panel:** Built-in interactive CMD-style terminal for real-time logging, connection status, and debugging without spawning an external OS console window.
* **Center / Right Area:** Real-time stick visualizer displaying the position and deflection of the left and right sticks within circular boundaries.

**Top Control Bar (Sliders + Numeric Inputs):**
1. **Sensitivity** — scales the input signal response.
2. **Dynamics** — controls acceleration smoothing and ramp-up intensity when using digital inputs like a keyboard (`0` to `255` smooth ramp; setting it to `0` completely disables inertia/smoothing).
3. **Frequency** — radio channel.

---

## 🛠 Tech Stack

* **Language:** C++
* **GUI & Serial Communication:** Qt (`QtWidgets`, `QtSerialPort`)
* **Input Handling (Gamepads / Keyboard):** SDL3
* **Build System:** CMake (dynamic linking via `.dll` / `.so`)
* **Hardware:** Arduino Nano v3 (USB Type-C), nRF24L01 transceiver module

---

## 📡 Binary Protocol Specification

* **Baudrate:** `115200` bps
* **PC Stream Rate:** `~60 Hz` (`~16 ms` interval)
* **Startup Timing:** Upon opening the COM port, the host waits `2000 ms` (allowing the Arduino Nano bootloader to complete its DTR reset) before sending a `CMD_PING` handshake packet.

### Packet Structure (8 Bytes)

| Byte | Field | Type | Description |
| :--- | :--- | :--- | :--- |
| `0` | `header1` | `uint8_t` | `0x55` (first start byte) |
| `1` | `header2` | `uint8_t` | `0xAA` (second start byte) |
| `2` | `type` | `uint8_t` | Command or data type code (see table below) |
| `3` | `leftX` | `uint8_t` | Payload 1 (Left stick X or frequency low byte) |
| `4` | `leftY` | `uint8_t` | Payload 2 (Left stick Y or frequency high byte) |
| `5` | `rightX` | `uint8_t` | Payload 3 (Right stick X or nRF24 channel) |
| `6` | `rightY` | `uint8_t` | Payload 4 (Right stick Y or reserved `0x00`) |
| `7` | `checksum` | `uint8_t` | Checksum: bitwise `XOR` (`^`) of bytes `0..6` |

### Command Codes (`type`)

| Code | Constant | Description |
| :--- | :--- | :--- |
| `0x01` | `CMD_PING` | Connection check request from PC to controller |
| `0x02` | `CMD_PONG` | Handshake acknowledgment from controller |
| `0x03` | `CMD_SET_FREQ` | Set transmission frequency / nRF24 radio channel |
| `0x10` | `DATA_STICKS` | Stick coordinates payload (`0..255`) |

### Receiver Packet Validation

```cpp
uint8_t expected = pkt.header1 ^ pkt.header2 ^ pkt.type ^ pkt.leftX ^ pkt.leftY ^ pkt.rightX ^ pkt.rightY;
bool isValid = (pkt.header1 == 0x55) && (pkt.header2 == 0xAA) && (pkt.checksum == expected);
```

---

## 🚀 Build & Run

### Prerequisites
* C++17 compatible compiler (MSVC / GCC / Clang)
* CMake 3.16+
* **Qt6** (`Core`, `Widgets`, `SerialPort` modules) and **SDL3** libraries

### Building with CMake

```bash
git clone https://github.com/LIRVEN5083/COM_Sender
cd COM_Sender

cmake -B build && cmake --build build
```

### Flashing the Firmware
1. Open the sketch from the `/firmware` directory in Arduino IDE or PlatformIO.
2. Select **Arduino Nano** (Processor: ATmega328P).
3. Upload the firmware and connect the board to your PC via USB Type-C.
