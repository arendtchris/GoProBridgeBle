#pragma once
#include <Arduino.h>
#include "Camera.h"
#include "msp.h"

#include <ArduinoJson.h>
class CommandParser {
public:
  void handle(Camera &camera, MSP &msp, String cmd);
};
