#pragma once

#include <Arduino.h>
#include "../src/msp.h"

void mspCommandTestStart(MSP& msp);
void mspCommandTestUpdate(MSP& msp);
void mspCommandTestHandleFrame(const MspFrame& frame);
bool mspCommandTestIsRunning();
