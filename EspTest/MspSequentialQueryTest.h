#pragma once

#include <Arduino.h>
#include "../src/msp.h"

void mspSequentialTestStart(MSP& msp);
void mspSequentialTestUpdate(MSP& msp);
void mspSequentialTestHandleFrame(const MspFrame& frame);
bool mspSequentialTestIsRunning();
