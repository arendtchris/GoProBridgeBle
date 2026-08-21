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


void CommandParser::handle(Camera &camera, String cmd) {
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
           
              break;
            }
          case 3:
            {
              
              Serial.println("info");
              break;
            }
          case 4:
            {
         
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

    
    default:
      {
   
        break;
      }
  }
}