#include <FrameGauge.h>

constexpr int RX_PIN = 16, TX_PIN = 17, DIR_PIN = 25;
constexpr uint8_t UNIT = 1;
constexpr uint16_t ADDRESS = 0;  // zero-based, change to match the meter
framegauge::Client meter;

struct Bus {
  bool transmit(const uint8_t* data, size_t size) {
    digitalWrite(DIR_PIN, HIGH);
    delayMicroseconds(10);
    size_t sent = Serial2.write(data, size);
    Serial2.flush();
    digitalWrite(DIR_PIN, LOW);
    return sent == size;
  }
  int readByte() { return Serial2.read(); }
} bus;

void setup() {
  pinMode(DIR_PIN, OUTPUT);
  digitalWrite(DIR_PIN, LOW);
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8E1, RX_PIN, TX_PIN);
}

void loop() {
  static uint32_t lastPoll = 0, lastNoise = 0;
  const uint32_t now = millis();
  if (meter.result() != framegauge::Result::Waiting) {
    // Dedicated single-client bus. Discard stale bytes and wait for silence.
    if (Serial2.available()) {
      Serial2.read();
      lastNoise = now;
      return;
    }
    if (now - lastPoll < 1000 || now - lastNoise < 5) return;
    lastPoll = now;
    if (!meter.start(bus, UNIT, framegauge::Table::Holding, ADDRESS, 2, now))
      Serial.println("Could not start transaction");
    return;
  }
  const auto status = meter.poll(bus, now);
  if (status == framegauge::Result::Waiting) return;
  uint16_t first, second;
  if (meter.value(0, first) && meter.value(1, second))
    Serial.printf("Registers: %u %u\n", unsigned(first), unsigned(second));
  else
    Serial.printf("Result %u, exception %u\n", unsigned(status), unsigned(meter.exceptionCode()));
}
