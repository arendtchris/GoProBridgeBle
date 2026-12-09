#pragma once

#include <Arduino.h>
#include <stdint.h>

/**
 * Unified async completion for BLE Command / Setting / Query paths.
 *
 * Sync:
 *   waiter.begin(requestId);
 *   writeCharacteristic(...);
 *   return waiter.wait(timeoutMs);
 *
 * Async observe:
 *   uint16_t before = waiter.seq();
 *   ... later: waiter.advancedSince(before)
 */
class BleWaiter {
public:
  // Beginnt eine Antwortwartephase; ID 0 akzeptiert die nächste beliebige Antwort.
  void begin(uint8_t requestId = 0)
  {
    id_ = requestId;
    status_ = 0xFF;
    done_ = false;
    pending_ = true;
  }

  // Setzt nur das Abschlussflag zurück, ohne Sequenz oder Antwortdaten zu ändern.
  void clearDone()
  {
    done_ = false;
  }

  /**
    * Übernimmt eine Notification und erhöht immer die Sequenznummer.
    * Eine laufende Wartephase wird nur bei passender ID (oder ID 0) abgeschlossen.
   */
  void complete(uint8_t responseId, uint8_t status)
  {
    ++seq_;
    if (pending_ && (id_ == 0 || id_ == responseId))
    {
      id_ = responseId;
      status_ = status;
      done_ = true;
      pending_ = false;
    }
    else if (!pending_)
    {
      id_ = responseId;
      status_ = status;
    }
  }

  /** Wartet bis zum Abschluss oder Timeout; true bedeutet Status 0x00. */
  bool wait(uint32_t timeoutMs) const
  {
    const uint32_t t0 = millis();
    while (!done_ && (millis() - t0) < timeoutMs)
      delay(10);
    return done_ && status_ == 0x00;
  }

  // Wartet auf eine neuere Notification als `before` und meldet deren Erfolg.
  bool waitSeq(uint16_t before, uint32_t timeoutMs) const
  {
    const uint32_t t0 = millis();
    while (!advancedSince(before) && (millis() - t0) < timeoutMs)
      delay(10);
    return advancedSince(before) && status_ == 0x00;
  }

  // Meldet, ob die aktuelle Antwortwartephase abgeschlossen ist.
  bool done() const { return done_; }
  // Meldet, ob derzeit eine Antwort erwartet wird.
  bool pending() const { return pending_; }
  // Liefert die ID der zuletzt zugeordneten Antwort.
  uint8_t id() const { return id_; }
  // Liefert den Status der zuletzt zugeordneten Antwort.
  uint8_t status() const { return status_; }
  // Liefert die Anzahl empfangener Notifications modulo 16 Bit.
  uint16_t seq() const { return seq_; }
  // Prüft, ob sich die Notification-Sequenz seit `before` geändert hat.
  bool advancedSince(uint16_t before) const { return seq_ != before; }
  // Meldet Erfolg, wenn eine Antwort abgeschlossen und ihr Status 0x00 ist.
  bool ok() const { return done_ && status_ == 0x00; }

private:
  volatile bool     pending_ = false;
  volatile bool     done_    = false;
  volatile uint8_t  id_      = 0;
  volatile uint8_t  status_  = 0xFF;
  volatile uint16_t seq_     = 0;
};
