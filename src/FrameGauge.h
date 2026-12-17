#pragma once
#include <stddef.h>
#include <stdint.h>

namespace framegauge {

enum class Table : uint8_t { Holding = 3, Input = 4 };
enum class Result : uint8_t {
  Idle, Waiting, Ok, Exception, Timeout, BadCrc, WrongReply, BadLength, TxError
};

inline uint16_t crc16(const uint8_t* bytes, size_t length) {
  uint16_t crc = 0xffff;
  while (length--) {
    crc ^= *bytes++;
    for (uint8_t bit = 0; bit < 8; ++bit)
      crc = (crc & 1) ? (crc >> 1) ^ 0xa001 : crc >> 1;
  }
  return crc;
}

// A port supplies transmit(bytes, length) and readByte() (-1 when empty).
// Transmit must release the half-duplex driver before it returns.
class Client {
 public:
  Result result() const { return state_; }
  uint8_t exceptionCode() const { return state_ == Result::Exception ? rx_[2] : 0; }
  bool value(uint16_t index, uint16_t& out) const {
    if (state_ != Result::Ok || index >= count_) return false;
    out = (uint16_t(rx_[3 + index * 2]) << 8) | rx_[4 + index * 2];
    return true;
  }

  template <class Port>
  bool start(Port& io, uint8_t unit, Table table, uint16_t address,
             uint16_t count, uint32_t nowMs, uint32_t timeoutMs = 500) {
    if (state_ == Result::Waiting || unit == 0 || unit > 247 ||
        (table != Table::Input && table != Table::Holding) ||
        !count || count > 125 || uint32_t(address) + count > 65536u ||
        !timeoutMs || timeoutMs > 0x7fffffffUL) return false;

    uint8_t cmd[] = {unit, uint8_t(table), uint8_t(address >> 8), uint8_t(address),
                     0, uint8_t(count), 0, 0};
    const uint16_t crc = crc16(cmd, 6);
    cmd[6] = uint8_t(crc);
    cmd[7] = uint8_t(crc >> 8);
    if (!io.transmit(cmd, sizeof cmd)) {
      state_ = Result::TxError;
      return false;
    }
    unit_ = unit;
    function_ = uint8_t(table);
    count_ = uint8_t(count);
    used_ = 0;
    expected_ = 0;
    started_ = nowMs;
    timeout_ = timeoutMs;
    state_ = Result::Waiting;
    return true;
  }

  template <class Port>
  Result poll(Port& io, uint32_t nowMs) {
    if (state_ != Result::Waiting) return state_;
    if (uint32_t(nowMs - started_) >= timeout_) return state_ = Result::Timeout;
    // Bound the time spent in a single iteration of loop().
    for (unsigned budget = 32; budget; --budget) {
      const int b = io.readByte();
      if (b < 0) break;
      rx_[used_++] = uint8_t(b);
      if (used_ == 3) {
        if (rx_[0] != unit_ ||
            (rx_[1] != function_ && rx_[1] != (function_ | 0x80)))
          return state_ = Result::WrongReply;
        if (rx_[1] & 0x80) expected_ = 5;
        else {
          if (rx_[2] != 2 * count_) return state_ = Result::BadLength;
          expected_ = 5 + 2 * count_;
        }
      }
      if (used_ == expected_) {
        const uint16_t wire = rx_[used_-2] | (uint16_t(rx_[used_-1]) << 8);
        if (crc16(rx_, used_-2) != wire) return state_ = Result::BadCrc;
        return state_ = (rx_[1] & 0x80) ? Result::Exception : Result::Ok;
      }
    }
    return state_;
  }

 private:
  Result state_ = Result::Idle;
  uint32_t started_ = 0, timeout_ = 0;
  uint16_t used_ = 0, expected_ = 0;
  uint8_t unit_ = 0, function_ = 0, count_ = 0;
  uint8_t rx_[255] = {};
};
}  // namespace framegauge
