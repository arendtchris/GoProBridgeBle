#ifndef CAMERA_H
#define CAMERA_H

#include <NimBLEDevice.h>
#include <map>
#include <string>

// ===================== GoPro BLE UUID-Konstanten =====================
// Zentrale Definitionen statt Magic-Strings im Code
#define GP_SERVICE_UUID        "FEA6"
#define GP_CMD_REQ_UUID        "b5f90072-aa8d-11e3-9046-0002a5d5c51b"  // Command Write
#define GP_CMD_RSP_UUID        "b5f90073-aa8d-11e3-9046-0002a5d5c51b"  // Command Response Notify
#define GP_SETTINGS_REQ_UUID   "b5f90074-aa8d-11e3-9046-0002a5d5c51b"  // Settings Write
#define GP_QUERY_REQ_UUID      "b5f90076-aa8d-11e3-9046-0002a5d5c51b"  // Query Write
#define GP_QUERY_RSP_UUID      "b5f90077-aa8d-11e3-9046-0002a5d5c51b"  // Query Response Notify

// Open GoPro Keep-Alive Command ID
#define GP_CMD_KEEP_ALIVE      0x5B

class Camera {
public:
  Camera();
  ~Camera();

  // Scan & Connect
  bool scan(uint32_t timeoutMs = 5000);
  bool connect();
  void disconnect();

  // Keep-Alive – muss aus loop() aufgerufen werden
  void keepAlive();

  // Status
  bool isConnected() const {
    return connected;
  }
  bool isEncrypted() const {
    return encrypted;
  }

  // Commands
  bool shutter(bool on);
  bool queryStatus();
  bool querySingleStatus(const uint8_t queryId);
  bool querySingleSetting(const uint8_t queryId);
  

  // Debug
  void printChannels();

  NimBLEClient* getClient() {
    return client;
  }

private:
  NimBLEAdvertisedDevice* device = nullptr;
  NimBLEClient* client = nullptr;

  bool connected = false;
  bool encrypted = false;
  bool bonded = false;

  NimBLEUUID goproUUID = NimBLEUUID(GP_SERVICE_UUID);

  // UUID → Characteristic*
  std::map<std::string, NimBLERemoteCharacteristic*> characteristics;

  // Command Response Tracking
  volatile bool cmdResponseReceived = false;
  volatile uint8_t lastCmdId = 0;
  volatile uint8_t lastCmdStatus = 0xFF;

  // Hilfsfunktionen
  bool waitForFlag(volatile bool& flag, uint32_t timeoutMs);
  bool waitForCommandResponse(uint32_t timeoutMs = 3000);
  bool setupNotifications();
  bool sendCommand(const uint8_t* data, size_t len);
  void parseQueryResponse(uint8_t* data, size_t length);

  static std::string uuidToStr(const NimBLEUUID& uuid);

  // Für Callbacks
  friend class CameraClientCallbacks;
  friend void cameraNotifyCallback(NimBLERemoteCharacteristic* c, uint8_t* data, size_t len, bool isNotify);

  static Camera* instance;
};

#endif