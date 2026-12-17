#include <FrameGauge.h>
#include <assert.h>
#include <initializer_list>
#include <string.h>
using namespace framegauge;

struct Port {
  uint8_t cmd[8], bytes[255];
  unsigned pos = 0, end = 0;
  bool fail = false;
  bool transmit(const uint8_t* p, size_t n) {
    assert(n == 8);
    memcpy(cmd, p, n);
    return !fail;
  }
  int readByte() { return pos < end ? bytes[pos++] : -1; }
  void reply(uint8_t unit, uint8_t function, uint8_t third, unsigned size) {
    memset(bytes, 0, sizeof bytes);
    pos = 0;
    end = size;
    bytes[0] = unit; bytes[1] = function; bytes[2] = third;
    const uint16_t crc = crc16(bytes, size-2);
    bytes[size-2] = uint8_t(crc); bytes[size-1] = uint8_t(crc >> 8);
  }
};

int main() {
  Port p;
  Client c;
  uint16_t word = 9;
  assert(!c.value(0, word) && word == 9);
  for (unsigned unit : {0u, 248u})
    assert(!c.start(p, unit, Table::Input, 0, 2, 0));
  assert(!c.start(p, 1, Table::Input, 65535, 2, 0));
  assert(!c.start(p, 1, Table::Input, 0, 0, 0));
  assert(!c.start(p, 1, Table::Input, 0, 126, 0));
  assert(!c.start(p, 1, Table::Input, 0, 1, 0, 0));
  assert(!c.start(p, 1, Table(6), 0, 1, 0));
  assert(c.start(p, 1, Table::Holding, 0, 2, 0));
  const uint8_t expected[] = {1,3,0,0,0,2,0xc4,0x0b};
  assert(memcmp(p.cmd, expected, 8) == 0);
  assert(!c.start(p, 2, Table::Input, 0, 1, 0));
  const uint8_t sample[] = {1,3,4,0,10,0,20,0xda,0x3e};
  memcpy(p.bytes, sample, sizeof sample);
  p.end = 4;
  assert(c.poll(p, 1) == Result::Waiting);
  p.end = sizeof sample;
  assert(c.poll(p, 2) == Result::Ok);
  assert(c.value(0,word) && word == 10);
  assert(c.value(1,word) && word == 20);
  assert(!c.value(2,word));
  assert(c.start(p,1,Table::Input,65535,1,3));
  p.reply(1,0x84,2,5);
  assert(c.poll(p,4) == Result::Exception && c.exceptionCode() == 2);
  assert(!c.value(0,word));
  for (int i=0;i<4;++i) {
    assert(c.start(p,1,Table::Input,0,1,5));
    p.reply(i==0 ? 2 : 1, i==1 ? 3 : 4, i==2 ? 255 : 2, 7);
    if (i==3) p.bytes[6] ^= 1;
    assert(c.poll(p,6) == (i<2 ? Result::WrongReply : i==2 ? Result::BadLength : Result::BadCrc));
  }
  assert(c.start(p,1,Table::Input,0,125,7));
  p.reply(1,4,250,255);
  for (int i=0;i<7;++i) assert(c.poll(p,8)==Result::Waiting);
  assert(c.poll(p,9)==Result::Ok && c.value(124,word));
  assert(c.start(p,1,Table::Input,0,1,0xfffffff0U,32));
  p.reply(1,4,2,7); p.end=3;
  assert(c.poll(p,15)==Result::Waiting && c.poll(p,16)==Result::Timeout);
  p.fail=true;
  assert(!c.start(p,1,Table::Input,0,1,40) && c.result()==Result::TxError);
}
