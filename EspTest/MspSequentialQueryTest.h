#pragma once

#include <Arduino.h>
#include "../src/msp.h"

enum class MspTestCase : uint8_t {
  Betaflight,
  Kiss
};

void mspSequentialTestStart(MSP& msp, MspTestCase testCase);
void mspSequentialTestUpdate(MSP& msp);
void mspSequentialTestHandleFrame(const MspFrame& frame);
bool mspSequentialTestIsRunning();
