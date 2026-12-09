#pragma once

#include <stddef.h>
#include <stdint.h>

/**
 * MsgAssembler – Open GoPro BLE Packetization
 *
 * Platform-independent packet assembler.
 * Start-Paket (Bit7=0) + Continuation (Bit7=1) → eine komplette Message.
 * feed() liefert true, wenn vollständig.
 *
 * No Arduino/ESP32 dependencies are required here, so this class can be
 * compiled both for the ESP32 firmware and as a native host unit test.
 */
class MsgAssembler {
public:
  // Preset protobuf responses can be larger than 512 bytes (e.g. 554 bytes).
  // Keep enough room for larger Open GoPro protobuf/query messages as well.
  static const size_t kMax = 2048;

  // Verwirft einen laufenden Aufbau und setzt den Assembler in den Ruhezustand.
  void reset();

  /**
   * @param pkt    Rohpaket von der Characteristic
   * @param pktLen Länge
   * @param out    Puffer mind. kMax+1
   * @param outLen gesetzte Ausgabelänge bei return true
   * @return true  Message komplett in out
   */
  bool feed(const uint8_t* pkt, size_t pktLen, uint8_t* out, size_t& outLen);

private:
  uint8_t  buf_[kMax] = {};
  size_t   expected_ = 0;
  size_t   got_ = 0;
  bool     assembling_ = false;
  size_t   pktcounter_ = 0;
};
