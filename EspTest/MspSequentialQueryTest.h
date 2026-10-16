#pragma once

#include <Arduino.h>
#include "../src/msp.h"

enum class MspTestCase : uint8_t {
  Betaflight,
  Kiss
};

// Initialisiert die Befehlsliste und startet den Testfall.
void mspSequentialTestStart(MSP& msp, MspTestCase testCase);
// Sendet fällige Anfragen und verbucht abgelaufene Antwort-Timeouts.
void mspSequentialTestUpdate(MSP& msp);
// Ordnet einen eingehenden Frame der aktuellen Anfrage zu und setzt den Test fort.
void mspSequentialTestHandleFrame(const MspFrame& frame);
// Meldet, ob der sequentielle MSP-Test noch aktiv ist.
bool mspSequentialTestIsRunning();
