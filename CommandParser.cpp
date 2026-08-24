#include "CommandParser.h"

JsonDocument jsonDoc;

/*
 * Beispiel-WiFi-Credentials (nur Info):
 * Hero11 mini  {"ssid":"GP24741864", "pass":"DPX-ykH-S9y"}
 * Hero11       {"ssid":"GoProhero11", "pass":"fj5-8qB-pny"}
 * Hero Session5{"ssid":"GP55153755", "pass":"share4620"}
 * Hero7 black  {"ssid":"GP24744372", "pass":"xYf-3c9-Kw8"}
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
  int option  = jsonDoc["option"]  | 0;

  switch (setting) {
    //----------------------------------------------------------
    // System Commands  setting = 0
    //----------------------------------------------------------
    case 0: {
      switch (option) {
        case 0:  // Shutter OFF
          camera.shutter(false);
          Serial.println("Aufnahme gestoppt");
          break;

        case 1:  // Shutter ON
          camera.shutter(true);
          Serial.println("Aufnahme läuft...");
          break;

        case 2:  // Query Status
          camera.queryStatus();
          break;

        case 3:  // MSP_RC
          msp.sendV1(105);
          break;

        case 4:  // MSP_STATUS
          msp.sendV1(101);
          break;

        case 5:  // Bonds anzeigen
          camera.printBonds();
          break;

        case 6:  // Alle Bonds löschen
          camera.deleteAllBonds();
          break;

        case 7:  // Einzelnen Bond löschen  {"setting":0,"option":7,"index":0}
          {
            int idx = jsonDoc["index"] | 0;
            camera.deleteBond(idx);
          }
          break;

        case 8:  // Manueller Reconnect
          Serial.println("Manueller Reconnect...");
          camera.disconnect();
          delay(200);
          if (NimBLEDevice::getNumBonds() > 0) {
            camera.connectBonded(0);
          } else if (camera.scan(4000)) {
            camera.connect();
          }
          break;

        case 9:  // Channels anzeigen
          camera.printChannels();
          break;

        case 10:  // Hardware-Info (Modell, FW, Serial)
          camera.queryHardwareInfo();
          break;

        default:
          Serial.println("Unknown System Command (option)");
          break;
      }
      break;
    }

    //----------------------------------------------------------
    // Single Status Query  setting = 1
    // {"setting":1,"option":"0x46"}
    //----------------------------------------------------------
    case 1: {
      const char* hexString = jsonDoc["option"] | "0x00";
      int id = strtol(hexString, nullptr, 16);
      Serial.printf("querySingleStatus  HEX:0x%02X  DEC:%d\n", id, id);
      camera.querySingleStatus((uint8_t)id);
      break;
    }

    //----------------------------------------------------------
    // Single Setting Query  setting = 2
    // {"setting":2,"option":"0x02"}
    //----------------------------------------------------------
    case 2: {
      const char* hexString = jsonDoc["option"] | "0x00";
      int id = strtol(hexString, nullptr, 16);
      Serial.printf("querySingleSetting  HEX:0x%02X  DEC:%d\n", id, id);
      camera.querySingleSetting((uint8_t)id);
      break;
    }

    default:
      Serial.println("Unknown setting");
      break;
  }
}
