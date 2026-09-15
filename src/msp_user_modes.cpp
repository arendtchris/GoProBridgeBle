#include "msp.h"

void MSP::printUserModeRanges() const
{
  Serial.println("--- USER mode range mapping ---");

  for (uint8_t i = 0; i < USER_MODE_COUNT; i++) {
    if (!userModeRangeValid_[i]) {
      Serial.printf("USER%u: not available\n", i + 1);
      continue;
    }

    const ModeRange& r = userModeRanges_[i];
    uint16_t current = 0;
    const bool haveCurrent = auxChannel(r.auxChannel, current);
    const uint16_t startUs = 900U + (uint16_t)r.startStep * 25U;
    const uint16_t endUs = 900U + (uint16_t)r.endStep * 25U;
    const char* source = userModeRangeOverride_[i] ? "TERMINAL" : "BETAFIGHT";

    Serial.printf(
      "USER%u: AUX%u  %u..%u us  step=%u..%u  current=%s%u  source=%s  %s\n",
      i + 1,
      r.auxChannel + 1,
      startUs,
      endUs,
      r.startStep,
      r.endStep,
      haveCurrent ? "" : "--",
      haveCurrent ? current : 0,
      source,
      isUserModeActive(i) ? "ON" : "OFF");
  }
}
