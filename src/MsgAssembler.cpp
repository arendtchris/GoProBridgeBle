#include "MsgAssembler.h"
#include "SerialDebug.h"

#include <cstring>

// Reset the assembler to the idle state.
//
// expected_     = number of message bytes announced by the BLE start header
// got_          = number of message bytes currently stored in buf_
// assembling_  = true while a multi-packet message is being reconstructed
void MsgAssembler::reset() {
  expected_ = 0;
  got_ = 0;
  pktcounter_ = 0;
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
      SerialDebug.printf("MsgAssembler::[Asm] Continuation ohne Start – verworfen\n");
      return false;
    }

    if ((b0 & 0x0F) != (pktcounter_ & 0x0F)) {
      SerialDebug.printf("MsgAssembler::[Asm] Continuation packet out of order: expected %zu, got %zu\n",
                         static_cast<size_t>(pktcounter_ & 0x0F),
                         static_cast<size_t>(b0 & 0x0F));
      reset();
      return false;
    }

    SerialDebug.printf("MsgAssembler::[Asm] continuation packet %zu (pktcounter_=%zu)\n",
                       static_cast<size_t>(b0 & 0x0F),
                       static_cast<size_t>(pktcounter_ & 0x0F));

    // One byte is consumed by the continuation header.
    const size_t chunk = pktLen - 1;

    // Never allow incoming data to exceed our fixed assembly buffer or the
    // announced message size.
    if (got_ + chunk > kMax || got_ + chunk > expected_) {
      SerialDebug.printf("MsgAssembler::[Asm] Buffer Overflow\n");
      reset();
      return false;
    }

    // Append only the continuation payload. The 0x80/0x81/0x82/... byte is
    // deliberately skipped.
    memcpy(buf_ + got_, pkt + 1, chunk);
    got_ += chunk;
    pktcounter_++;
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

      SerialDebug.printf("MsgAssembler::[Asm] start packet 5bit, expected=%zu\n", expected_);

    } else if (hdrType == 0x01) {
      // Two-byte length form. The lower five bits of b0 contain the high
      // length bits and pkt[1] contains the low eight bits.
      if (pktLen < 2) return false;
      expected_ = (static_cast<size_t>(b0 & 0x1F) << 8) | pkt[1];

      SerialDebug.printf("MsgAssembler::[Asm] start packet 13bit, expected=%zu\n", expected_);

      hdrLen = 2;
    } else if (hdrType == 0x02) {
      // Three-byte length form. The complete 16-bit message length follows
      // the header byte in big-endian order.
      if (pktLen < 3) return false;
      expected_ = (static_cast<size_t>(pkt[1]) << 8) | pkt[2];

      SerialDebug.printf("MsgAssembler::[Asm] start packet 16bit, expected=%zu\n", expected_);
      hdrLen = 3;
    } else {
      // Header type 3 is not handled by this assembler.
      SerialDebug.printf("MsgAssembler::[Asm] Unbekannter Header-Typ\n");
      reset();
      return false;
    }

    // Reject a message that cannot fit into the assembler's fixed buffer.
    if (expected_ > kMax) {
      SerialDebug.printf("MsgAssembler::[Asm] Message too large (%u)\n", static_cast<unsigned>(expected_));
      reset();
      return false;
    }

    // We have a valid start packet, so begin a new assembly operation.
    assembling_ = true;
    got_ = 0;

    // Everything after the start header belongs to the actual GoPro message.
    const size_t chunk = pktLen - hdrLen;
    if (chunk > kMax || chunk > expected_) {
      reset();
      return false;
    }

    memcpy(buf_, pkt + hdrLen, chunk);
    got_ = chunk;
  }

  // --------------------------------------------------------------------------
  // MESSAGE COMPLETE?
  // --------------------------------------------------------------------------
  // The start header tells us exactly how many message bytes are expected.
  // Once that many bytes have been collected, the message can be delivered.
  if (assembling_ && got_ == expected_) {
    // Most GoPro query responses are passed to the existing Camera parsers
    // without the BLE transport header. Preset protobuf responses are handled
    // the same way, so the assembled output always begins with the actual
    // GoPro message payload.
    memcpy(out, buf_, expected_);
    outLen = expected_;

    // The message has been delivered. Prepare for the next independent BLE
    // message.
    reset();
    return true;
  }

  // More continuation packets are still required.
  return false;
}
