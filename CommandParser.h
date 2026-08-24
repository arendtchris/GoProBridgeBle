#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "Camera.h"
#include "msp.h"

/**
 * CommandParser – JSON-Befehle von USB-Serial (und Web, gefiltert)
 *
 * Format: {"setting":N,"option":M, ...}
 * setting 0 = System (Shutter, Bonds, Reconnect, Hardware-Info, …)
 * setting 1 = Single Status Query
 * setting 2 = Single Setting Query
 */
class CommandParser {
public:
  /** Einen JSON-Befehl ausführen. */
  void handle(Camera& camera, MSP& msp, String cmd);
};
