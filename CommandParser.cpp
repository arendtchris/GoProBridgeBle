#include "CommandParser.h"

JsonDocument jsonDoc;


/*
 * DPX-ykH-S9y
Hero11 mini
{"option":0,"setting": 0,"ssid":"GP24741864", "pass":"DPX-ykH-S9y"}
Hero11
{"option":0,"setting": 0,"ssid":"GoProhero11", "pass":"fj5-8qB-pny"}
Hero Session 5
{"option":0,"setting": 0,"ssid":"GP55153755", "pass":"share4620"} 
Hero7 black
{"option":0,"setting": 0,"ssid":"GP24744372", "pass":"xYf-3c9-Kw8"}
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
