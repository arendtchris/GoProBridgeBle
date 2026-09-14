#pragma once

#include "msp.h"

/**
 * Non-blocking MSP query test.
 * Sends safe/read-only MSP v1 commands one by one and waits for the FC reply
 * before continuing. No configuration/write commands are sent.
 */
void mspTestStart(MSP &msp);
void mspTestUpdate(MSP &msp);
bool mspTestHandleFrame(const MspFrame &f);
bool mspTestIsRunning();
