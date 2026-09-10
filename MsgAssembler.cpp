#include "MsgAssembler.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

#if defined(ARDUINO)
#include <Arduino.h>
#endif

namespace {

// MsgAssembler is also used by the standalone host tests, where Arduino's
// Serial API does not exist. Keep all debug-output differences in this small
// helper so the actual message-assembly logic stays platform independent.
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
  // Host build (Windows/Linux/macOS): write the formatted debug output
  // directly to stdout. This makes the same MsgAssembler diagnostics visible
  // in the standalone console test as they are on the Arduino Serial console.
  va_list args;
  va_start(args, format);
  vprintf(format, args);
  va_end(args);
}
#endif

} // namespace

// Reset the assembler to the idle state.
//
// expected_     = number of message bytes announced by the BLE start header
// got_          = number of message bytes currently stored in buf_
// assembling_  = true while a multi-packet message is being reconstructed
void MsgAssembler::reset() {
  expected_ = 0;
  got_ = 0;
  assembling_ = false;
}

// Feed one raw GoPro BLE notification into the assembler.
//
// A BLE notification is a TRANSPORT packet, not necessarily a complete GoPro
// message. GoPro uses a small packet header to indicate either:
//
//   1. a new message (start packet), including the message length, or
//   2. a continuation packet belonging to the previous start packet.
//
// The packet header is removed here. The bytes belonging to the actual GoPro
// message are accumulated in buf_. Once expected_ bytes have been received,
// the complete message is copied to out and the function returns true.
//
// Example from testmsg1:
//
//   Packet 0:
//     20 5B 3C 00 04 ...
//     ^^^^^ transport header
//           ^^^^^^^^^^^^^ message bytes
//
//   Packet 1:
//     80 63 6B 04 ...
//     ^^ transport header (continuation #0)
//        ^^^^^^^^^^^^^^^ message bytes
//
//   Packet 2:
//     81 32 2E 30 ...
//     ^^ continuation #1
//        ^^^^^^^^^^^^^^^ message bytes
//
// The resulting buf_ therefore contains one contiguous GoPro message instead
// of several BLE transport packets.
bool MsgAssembler::feed(const uint8_t* pkt, size_t pktLen, uint8_t* out, size_t& outLen) {
  outLen = 0;

  // Nothing useful can be assembled without an input packet or output buffer.
  if (!pkt || pktLen == 0 || !out) return false;

  const uint8_t b0 = pkt[0];

  // --------------------------------------------------------------------------
  // CONTINUATION PACKET
  // --------------------------------------------------------------------------
  // Bit 7 set means this packet continues a message whose start packet has
  // already been received.
  //
  // The first byte is the continuation sequence number:
  //
  //   0x80 -> continuation packet 0
  //   0x81 -> continuation packet 1
  //   0x82 -> continuation packet 2
  //   0x83 -> continuation packet 3
  //   ...
  //
  // The sequence byte itself is transport information and is NOT copied into
  // the reconstructed message. Only bytes from pkt[1] onward are payload.
  if (b0 & 0x80) {
    // A continuation packet without a preceding start packet cannot be
    // associated with a message, so discard it.
    if (!assembling_) {
      if (debug_) asmDebugPrint("[Asm] Continuation ohne Start – verworfen\n");
      return false;
    }

    // One byte is consumed by the continuation header.
    const size_t chunk = pktLen - 1;

    // Never allow incoming data to exceed our fixed assembly buffer.
    if (got_ + chunk > kMax) {
      if (debug_) asmDebugPrint("[Asm] Buffer Overflow\n");
      reset();
      return false;
    }

    // Append only the continuation payload. The 0x80/0x81/0x82/... byte is
    // deliberately skipped.
    memcpy(buf_ + got_, pkt + 1, chunk);
    got_ += chunk;
  }

  // --------------------------------------------------------------------------
  // START PACKET
  // --------------------------------------------------------------------------
  // Bit 7 clear means this packet starts a new GoPro message.
  //
  // The upper header bits select the size of the length field. GoPro supports
  // three useful start-header forms here:
  //
  //   hdrType 0:  [1 byte header]   length = b0 & 0x1F
  //   hdrType 1:  [2 byte header]   length = ((b0 & 0x1F) << 8) | pkt[1]
  //   hdrType 2:  [3 byte header]   length = (pkt[1] << 8) | pkt[2]
  //
  // For testmsg1 the first packet is:
  //
  //   20 5B 3C 00 04 ...
  //   ^^ ^^
  //   |  +-- extended length information
  //   +----- start/extended-header indicator
  //
  // Therefore hdrLen is 2 and the actual GoPro message starts at pkt[2]:
  //
  //   3C 00 04 00 00 00 ...
  else {
    const uint8_t hdrType = (b0 >> 5) & 0x03;
    size_t hdrLen = 0;

    if (hdrType == 0x00) {
      // Short form: the lower five bits contain the complete message length.
      expected_ = b0 & 0x1F;
      hdrLen = 1;
    } else if (hdrType == 0x01) {
      // Two-byte length form. The lower five bits of b0 contain the high
      // length bits and pkt[1] contains the low eight bits.
      if (pktLen < 2) return false;
      expected_ = (static_cast<size_t>(b0 & 0x1F) << 8) | pkt[1];
      hdrLen = 2;
    } else if (hdrType == 0x02) {
      // Three-byte length form. The complete 16-bit message length follows
      // the header byte in big-endian order.
      if (pktLen < 3) return false;
      expected_ = (static_cast<size_t>(pkt[1]) << 8) | pkt[2];
      hdrLen = 3;
    } else {
      // Header type 3 is not handled by this assembler.
      if (debug_) asmDebugPrint("[Asm] Unbekannter Header-Typ\n");
      reset();
      return false;
    }

    // Reject a message that cannot fit into the assembler's fixed buffer.
    if (expected_ > kMax) {
      if (debug_) asmDebugPrint("[Asm] Message too large (%u)\n",
                                static_cast<unsigned>(expected_));
      reset();
      return false;
    }

    // We have a valid start packet, so begin a new assembly operation.
    assembling_ = true;
    got_ = 0;

    // Everything after the start header belongs to the actual GoPro message.
    const size_t chunk = pktLen - hdrLen;
    if (chunk > kMax) {
      reset();
      return false;
    }

    memcpy(buf_, pkt + hdrLen, chunk);
    got_ = chunk;
  }

  // --------------------------------------------------------------------------
  // MESSAGE COMPLETE?
  // --------------------------------------------------------------------------
  // A message is complete as soon as we have received at least the number of
  // bytes announced by the start header.
  if (assembling_ && got_ >= expected_) {
    // Most GoPro query responses are handed to the existing Camera parsers
    // with a leading length/framing byte preserved. There is one important
    // exception: preset protobuf messages.
    //
    // Preset protobuf responses start directly with:
    //
    //   F5 F2 ...   (preset response)
    //   F5 F3 ...   (related preset response)
    //
    // For these messages the Camera parser expects the protobuf data itself at
    // output[0], so no additional framing byte is inserted.
    const bool isPresetProtobuf = expected_ >= 2 &&
                                  buf_[0] == 0xF5 &&
                                  (buf_[1] == 0xF2 || buf_[1] == 0xF3);

    if (isPresetProtobuf) {
      // Protobuf: return exactly the reconstructed message.
      memcpy(out, buf_, expected_);
      outLen = expected_;
    } else {
      // Legacy GoPro response framing:
      //
      //   short message: [length][message]
      //   long message : [FF][message]
      //
      // For testmsg1 the assembled message is 91 bytes, therefore the first
      // byte is FF and the output contains 92 bytes in total.
      out[0] = (expected_ <= 0x1F) ? static_cast<uint8_t>(expected_ & 0x1F)
                                   : static_cast<uint8_t>(0xFF);
      memcpy(out + 1, buf_, expected_);
      outLen = expected_ + 1;
    }

    // The message has been delivered. Prepare for the next independent BLE
    // message.
    reset();
    return true;
  }

  // More continuation packets are still required.
  return false;
}
