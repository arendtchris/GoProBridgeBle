#ifndef CAMERA_H
#define CAMERA_H

#include <NimBLEDevice.h>
#include <map>
#include <string>

class Camera {
public:
  Camera();
  ~Camera();

  // NimBLE Stack initialisieren (einmal in setup() aufrufen)
  bool begin();

  // Scan & Connect
  bool scan(uint32_t timeoutMs = 5000);
  bool connect();
  bool connectBonded(int index = 0);   // Connect über Bond-Store (ohne Scan)
  // Bond zuerst, sonst Scan + Connect
  bool connectAuto(uint32_t scanTimeoutMs = 5000);
  void disconnect();

  // Non-blocking: Auto-Reconnect + periodische Status-Abfrage
  // → in loop() aufrufen
  void update();

  // Status
  bool isConnected() const { return connected; }
  bool isEncrypted() const { return encrypted; }

  // Gespeicherte GoPro-Statuswerte (werden von parseQueryResponse befüllt)
  uint8_t  getBatteryPercent() const       { return batteryPercent; }
  uint8_t  getBatteryBars() const          { return batteryBars; }
  bool     isEncoding() const              { return encodingActive; }
  bool     isSystemBusy() const            { return systemBusy; }
  uint32_t getRemainingVideoSeconds() const{ return remainingVideoSeconds; }

  // Hardware-Info (Command 0x3C Get Hardware Info)
  const std::string& getModelName() const       { return modelName; }
  const std::string& getFirmwareVersion() const { return firmwareVersion; }
  const std::string& getSerialNumber() const    { return serialNumber; }
  uint8_t getModelNumber() const                { return modelNumber; }

  // Commands
  bool shutter(bool on);
  bool queryStatus();
  bool queryHardwareInfo();
  bool querySingleStatus(const uint8_t queryId);
  bool querySingleSetting(const uint8_t queryId);

  // RC → Shutter (Edge-Detection, Thresholds aus config.h)
  // true = Shutter-Befehl wurde ausgelöst
  bool applyRcShutter(uint16_t rcValue);
  int8_t   getLastRcShutterState() const { return lastRcShutterState; }  // -1/0/1
  uint16_t getLastRcValue() const        { return lastRcValue; }

  // Bond-Verwaltung / Debug
  void printBonds();
  void printChannels();
  bool deleteAllBonds();
  bool deleteBond(int index);

  // Name zu Adresse (NimBLE speichert keinen Namen → eigener Store)
  void rememberPeerName(const std::string& addr, const std::string& name);
  std::string getPeerName(const std::string& addr) const;
  std::string getLastPeerName() const { return lastPeerName; }

  NimBLEClient* getClient() { return client; }

private:
  void loadNameStore();
  void saveNameStore();
  NimBLEAdvertisedDevice* device = nullptr;
  NimBLEClient* client = nullptr;

  bool connected = false;
  bool encrypted = false;
  bool bonded = false;

  // GoPro Live-Status (aus Query-Response)
  uint8_t  batteryPercent = 0;
  uint8_t  batteryBars = 0;
  bool     encodingActive = false;
  bool     systemBusy = false;
  uint32_t remainingVideoSeconds = 0;

  // Hardware-Info (0x3C)
  uint8_t     modelNumber = 0;
  std::string modelName;
  std::string firmwareVersion;
  std::string serialNumber;

  // Auto-Reconnect
  bool     wantConnected = false;     // true, sobald einmal erfolgreich verbunden
  uint32_t lastReconnectAttempt = 0;
  uint32_t lastStatusQuery = 0;
  static const uint32_t RECONNECT_INTERVAL_MS = 5000;
  static const uint32_t STATUS_QUERY_INTERVAL_MS = 2000;

  // RC-Shutter Edge-Detection
  int8_t   lastRcShutterState = -1;   // -1 unbekannt, 0 OFF, 1 ON
  uint16_t lastRcValue = 0;

  // Adresse (string) → Anzeigename (Scan/Connect)
  std::map<std::string, std::string> peerNames;
  std::string lastPeerName;
  std::string lastPeerAddr;

  NimBLEUUID goproUUID = NimBLEUUID("FEA6");

  // UUID → Characteristic*
  std::map<std::string, NimBLERemoteCharacteristic*> characteristics;

  // Command Response Tracking
  volatile bool cmdResponseReceived = false;
  volatile uint8_t lastCmdId = 0;
  volatile uint8_t lastCmdStatus = 0xFF;
  uint8_t lastCmdPayload[128] = {};
  volatile size_t lastCmdPayloadLen = 0;

  // Hilfsfunktionen
  bool waitForFlag(volatile bool& flag, uint32_t timeoutMs);
  bool waitForCommandResponse(uint32_t timeoutMs = 3000);
  bool setupNotifications();
  bool sendCommand(const uint8_t* data, size_t len);
  void parseQueryResponse(uint8_t* data, size_t length);
  void parseHardwareInfoResponse(uint8_t* data, size_t length);
  void handleCommandResponse(uint8_t* data, size_t length);  // GP-0073: kopieren
  bool finishConnect();   // gemeinsamer Teil nach erfolgreichem client->connect()

  static std::string uuidToStr(const NimBLEUUID& uuid);

  // Für Callbacks
  friend class CameraClientCallbacks;
  friend void cameraNotifyCallback(NimBLERemoteCharacteristic* c, uint8_t* data, size_t len, bool isNotify);

  static Camera* instance;
};

#endif
