#pragma once
#include <Arduino.h>
#include "Camera.h"
#include <ArduinoJson.h>
class CommandParser {
public:
  void handle(Camera &camera, String cmd);
};
