# FrameGauge

[![Check](https://github.com/JesleenAhd/esp32-modbus-rtu/actions/workflows/check.yml/badge.svg)](https://github.com/JesleenAhd/esp32-modbus-rtu/actions/workflows/check.yml) · [Latest release](https://github.com/JesleenAhd/esp32-modbus-rtu/releases/latest) · [MIT license](LICENSE)

Read-only Modbus RTU client for ESP32 with bounded buffers, CRC checks and non-blocking polling.

Read a meter from an Arduino loop while leaving time for the rest of the application. The header uses fixed storage, sends one request at a time and never issues a register write.

## Quick start

1. Download the source ZIP from the release. In Arduino IDE use **Sketch → Include Library → Add .ZIP Library**. Install the Espressif ESP32 board package.
2. Open [ReadMeter](examples/ReadMeter/ReadMeter.ino). Set the unit, zero-based register offset, baud rate and parity from your device manual. Choose holding registers (03) or input registers (04).
3. Connect a suitable 3.3 V logic RS-485 transceiver on an isolated test bench. Use the pin map below or adjust it to your board. Open Serial Monitor at 115200 baud.

| ESP32 example | Transceiver |
| --- | --- |
| GPIO 17 · TX2 | DI |
| GPIO 16 · RX2 | RO |
| GPIO 25 | DE and active-low RE tied together |
| Logic GND | Logic-side ground |

Follow the transceiver and device manuals for supply, isolation, polarity, termination and biasing. Never wire the differential bus directly to a GPIO. The example assumes a dedicated, single-client bus at 9600 baud, 8E1.

## Reading words

```cpp
#include <FrameGauge.h>
framegauge::Client meter;

// Once per transaction, when the bus is idle
bool started = meter.start(bus, 1, framegauge::Table::Holding, 0, 2, millis());

// In loop(), while waiting
auto status = meter.poll(bus, millis());
uint16_t word;
if (status == framegauge::Result::Ok && meter.value(0, word)) {
  // Interpret the word according to the device register map.
}
```

The snippet uses the [Bus adapter](examples/ReadMeter/ReadMeter.ino) and shows the two phases separately. A port implements `bool transmit(const uint8_t*, size_t)` and `int readByte()`. Transmit can block briefly while the UART drains. Release the driver before returning and return −1 from readByte when no byte is available.

| Contract | Behavior |
| --- | --- |
| Start | Unit 1–247, address 0–65535, 1–125 contiguous words. Invalid or overlapping starts return false. Transmission failure sets TxError. |
| Poll | Consumes up to 32 bytes per call. Call frequently until the result leaves Waiting. The default transaction timeout is 500 ms. |
| Read | On Ok, value(index, out) returns an unsigned big-endian word. Results stay available until the next transaction. |
| Recover | Inspect exceptionCode() for Exception. On Timeout, WrongReply, BadLength or BadCrc, discard residual bytes and wait for line silence before retrying. |

The client verifies reply unit, function, byte count and CRC. It has a 255-byte receive buffer and handles unsigned millisecond timer wrap. The caller owns line timing, recovery, retries and multi-register word ordering. There is no frame resynchronization or inter-character timer inside the parser.

## Build and test

The host tests need a C++11 compiler. From the repository root on Linux or macOS, run

```sh
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -Isrc tests/test.cpp -o /tmp/check
/tmp/check
```

GitHub Actions runs the host tests and builds the sketches for the generic ESP32 board. Compilation and simulated tests do not validate a physical installation.

## Contributing

[Contribution guide](CONTRIBUTING.md) · [Report a bug](https://github.com/JesleenAhd/esp32-modbus-rtu/issues/new) · [MIT license](LICENSE)
