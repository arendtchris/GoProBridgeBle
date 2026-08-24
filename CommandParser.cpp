#include "CommandParser.h"

JsonDocument jsonDoc;


/*
 * Beispiel-Befehle:
 * {"option":0,"setting": 0}              → Shutter Stop
 * {"option":1,"setting": 0}              → Shutter Start
 * {"option":"0x46","setting": 1}         → Battery-Status abfragen
 */


void CommandParser::handle(Camera& camera, MSP& msp, String cmd) {
  cmd.trim();

  DeserializationError err = deserializeJson(jsonDoc, cmd);

  if (err) {
    Serial.print("JSON Error: ");
    Serial.println(err.c_str());
    return;
  }

  int setting = jsonDoc["setting"] | -1;
  int option = jsonDoc["option"] | 0;

  switch (setting) {
    //----------------------------------------------------------
    // System Commands
    //----------------------------------------------------------
    case 0:
      {
        switch (option) {
          case 0:
            {
              camera.shutter(false);
              Serial.println("Aufnahme gestoppt");

              break;
            }
          case 1:
            {

              camera.shutter(true);
              Serial.println("Aufnahme läuft...");

              break;
            }
          case 2:
            {

              camera.queryStatus();
              break;
            }
          case 3:
            {

              msp.sendV1(105);  // MSP_RC
              break;
            }
          case 4:
            {

              msp.sendV1(101);  // MSP_STATUS
                break;
            }



          default:
            {
              Serial.println("Unknown System Command");
              break;
            }
        }
        break;
      }
    case 1:
      {
        const char* hexString = jsonDoc["option"] | "0x00";

        int option = strtol(hexString, nullptr, 16);

        Serial.println("queryStatus   ...");
        Serial.printf("HEX: 0x%02X\n", option);
        Serial.printf("DEC: %d\n", option);

        camera.querySingleStatus(option);
        break;
      }
    case 2:
      {
        const char* hexString = jsonDoc["option"] | "0x00";

        int option = strtol(hexString, nullptr, 16);

        Serial.println("querySetting   ...");
        Serial.printf("HEX: 0x%02X\n", option);
        Serial.printf("DEC: %d\n", option);

        camera.querySingleSetting(option);
        break;
      }
    default:
      {
        Serial.println("Unknown System Command");
        break;
      }
  }
}
