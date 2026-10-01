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
  void begin(uint8_t requestId = 0)
  {
    id_ = requestId;
    status_ = 0xFF;
    done_ = false;
    pending_ = true;
  }

  void clearDone()
  {
    done_ = false;
  }

  /**
   * Notify path: always advances seq.
   * Sets done only if a wait is pending and (id matches or begin used id 0).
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

  /** Block until done or timeout. True if done && status == 0x00. */
  bool wait(uint32_t timeoutMs) const
  {
    const uint32_t t0 = millis();
    while (!done_ && (millis() - t0) < timeoutMs)
      delay(10);
    return done_ && status_ == 0x00;
  }

  bool waitSeq(uint16_t before, uint32_t timeoutMs) const
  {
    const uint32_t t0 = millis();
    while (!advancedSince(before) && (millis() - t0) < timeoutMs)
      delay(10);
    return advancedSince(before) && status_ == 0x00;
  }

  bool done() const { return done_; }
  bool pending() const { return pending_; }
  uint8_t id() const { return id_; }
  uint8_t status() const { return status_; }
  uint16_t seq() const { return seq_; }
  bool advancedSince(uint16_t before) const { return seq_ != before; }
  bool ok() const { return done_ && status_ == 0x00; }

private:
  volatile bool     pending_ = false;
  volatile bool     done_    = false;
  volatile uint8_t  id_      = 0;
  volatile uint8_t  status_  = 0xFF;
  volatile uint16_t seq_     = 0;
};
