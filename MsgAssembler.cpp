#include "MsgAssembler.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

#if defined(ARDUINO)
#include <Arduino.h>
#endif

namespace {

#if defined(ARDUINO)
void asmDebugPrint(const char* format, ...)
{
  char buffer[128];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  Serial.print(buffer);
}
#else
void asmDebugPrint(const char* format, ...)
{
  (void)format;
}
#endif

} // namespace

void MsgAssembler::reset() {
  expected_ = 0;
  got_ = 0;
  assembling_ = false;
}

bool MsgAssembler::feed(const uint8_t* pkt, size_t pktLen, uint8_t* out, size_t& outLen) {
  outLen = 0;
  if (!pkt || pktLen == 0 || !out) return false;

  const uint8_t b0 = pkt[0];

  // ---- Continuation: Bit7 = 1 ----
  if (b0 & 0x80) {
    if (!assembling_) {
      if (debug_) asmDebugPrint("[Asm] Continuation ohne Start – verworfen\n");
      return false;
    }
    const size_t chunk = pktLen - 1;
    if (got_ + chunk > kMax) {
      if (debug_) asmDebugPrint("[Asm] Buffer Overflow\n");
      reset();
      return false;
    }
    memcpy(buf_ + got_, pkt + 1, chunk);
    got_ += chunk;
  }
  // ---- Start-Paket: Bit7 = 0 ----
  else {
    const uint8_t hdrType = (b0 >> 5) & 0x03;
    size_t hdrLen = 0;

    if (hdrType == 0x00) {
      expected_ = b0 & 0x1F;
      hdrLen = 1;
    } else if (hdrType == 0x01) {
      if (pktLen < 2) return false;
      expected_ = (static_cast<size_t>(b0 & 0x1F) << 8) | pkt[1];
      hdrLen = 2;
    } else if (hdrType == 0x02) {
      if (pktLen < 3) return false;
      expected_ = (static_cast<size_t>(pkt[1]) << 8) | pkt[2];
      hdrLen = 3;
    } else {
      if (debug_) asmDebugPrint("[Asm] Unbekannter Header-Typ\n");
      reset();
      return false;
    }

    if (expected_ > kMax) {
      if (debug_) asmDebugPrint("[Asm] Message too large (%u)\n",
                                static_cast<unsigned>(expected_));
      reset();
      return false;
    }

    assembling_ = true;
    got_ = 0;
    const size_t chunk = pktLen - hdrLen;
    if (chunk > kMax) {
      reset();
      return false;
    }
    memcpy(buf_, pkt + hdrLen, chunk);
    got_ = chunk;
  }

  if (assembling_ && got_ >= expected_) {
    // Normal GoPro query responses are passed to the legacy parsers with
    // their length byte preserved. Protobuf query responses are different:
    // the Camera parser expects the protobuf message itself to start at byte 0.
    // NotifyPresetStatus starts with feature 0xF5 and action 0xF2/F3.
    const bool isPresetProtobuf = expected_ >= 2 &&
                                  buf_[0] == 0xF5 &&
                                  (buf_[1] == 0xF2 || buf_[1] == 0xF3);
    if (isPresetProtobuf) {
      memcpy(out, buf_, expected_);
      outLen = expected_;
    } else {
      out[0] = (expected_ <= 0x1F) ? static_cast<uint8_t>(expected_ & 0x1F)
                                   : static_cast<uint8_t>(0xFF);
      memcpy(out + 1, buf_, expected_);
      outLen = expected_ + 1;
    }
    reset();
    return true;
  }
  return false;
}
