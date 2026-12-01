#include "ld2450.h"

const uint8_t LD2450_CMD_ENABLE_CFG[14]   = {0xFD,0xFC,0xFB,0xFA, 0x04,0x00, 0xFF,0x00, 0x01,0x00, 0x04,0x03,0x02,0x01};
const uint8_t LD2450_CMD_MULTI_TARGET[12] = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0x90,0x00,            0x04,0x03,0x02,0x01};
const uint8_t LD2450_CMD_SINGLE_TARGET[12]= {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0x80,0x00,            0x04,0x03,0x02,0x01};
const uint8_t LD2450_CMD_END_CFG[12]      = {0xFD,0xFC,0xFB,0xFA, 0x02,0x00, 0xFE,0x00,            0x04,0x03,0x02,0x01};

static const uint8_t HDR[4] = {0xAA, 0xFF, 0x03, 0x00};

int16_t LD2450Parser::decodeSigned(uint16_t raw) {
  int16_t mag = (int16_t)(raw & 0x7FFF);
  return (raw & 0x8000) ? mag : (int16_t)-mag;
}

bool LD2450Parser::feed(uint8_t b, RadarFrame& out) {
  // Hunt for the 4-byte header, restarting cleanly on a mismatch.
  if (idx_ < 4) {
    if (b == HDR[idx_]) { buf_[idx_++] = b; }
    else { idx_ = (b == HDR[0]) ? 1 : 0; if (idx_) buf_[0] = b; }
    return false;
  }
  buf_[idx_++] = b;
  if (idx_ < sizeof(buf_)) return false;
  idx_ = 0;

  if (buf_[28] != 0x55 || buf_[29] != 0xCC) return false;

  for (int i = 0; i < 3; i++) {
    const uint8_t* p = &buf_[4 + i * 8];
    uint16_t rx = p[0] | (p[1] << 8);
    uint16_t ry = p[2] | (p[3] << 8);
    uint16_t rs = p[4] | (p[5] << 8);
    uint16_t rr = p[6] | (p[7] << 8);
    RadarTarget& t = out.t[i];
    t.valid = !(rx == 0 && ry == 0 && rs == 0 && rr == 0);
    t.x_mm = decodeSigned(rx);
    t.y_mm = decodeSigned(ry);
    t.speed_cms = decodeSigned(rs);
    if (t.y_mm <= 0) t.valid = false;   // behind the sensor or garbage
  }
  return true;
}
