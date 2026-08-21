#include "Camera.h"
#include "CommandParser.h"
Camera camera;
CommandParser parser;
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=== GoPro Camera Class Demo ===");

  // NimBLE global initialisieren
  NimBLEDevice::init("");
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

  if (!camera.scan(5000)) {
    Serial.println("Scan fehlgeschlagen");
    return;
  }

  if (!camera.connect()) {
    Serial.println("Connect fehlgeschlagen");
    return;
  }

  //camera.printChannels();

  // Test
  camera.queryStatus();
  delay(800);
return;
  if (camera.shutter(true)) {
    Serial.println("Aufnahme läuft...");
    delay(4000);
    camera.shutter(false);
    Serial.println("Aufnahme gestoppt");
  }
}

void loop() {
  
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    Serial.println(cmd);
      parser.handle( camera, cmd);
     
  }

}