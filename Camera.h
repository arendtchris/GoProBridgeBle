#ifndef CAMERA_H
#define CAMERA_H

#include <NimBLEDevice.h>
#include <map>
#include <string>

/**
 * Open GoPro BLE UUIDs (GP-XXXX → b5f9XXXX-aa8d-11e3-9046-0002a5d5c51b)
 * Service FEA6 = Control & Query
 */
namespace GoProBle {
  static constexpr const char* SERVICE   = "FEA6";
  static constexpr const char* CMD_REQ   = "b5f90072-aa8d-11e3-9046-0002a5d5c51b";  // GP-0072
  static constexpr const char* CMD_RSP   = "b5f90073-aa8d-11e3-9046-0002a5d5c51b";  // GP-0073
  static constexpr const char* SETTINGS  = "b5f90074-aa8d-11e3-9046-0002a5d5c51b";  // GP-0074
  static constexpr const char* SETTINGS_RSP = "b5f90075-aa8d-11e3-9046-0002a5d5c51b"; // GP-0075
  static constexpr const char* QUERY_REQ = "b5f90076-aa8d-11e3-9046-0002a5d5c51b";  // GP-0076
  static constexpr const char* QUERY_RSP = "b5f90077-aa8d-11e3-9046-0002a5d5c51b";  // GP-0077
}

/**
 * Camera – GoPro BLE Client (Open GoPro / Service FEA6)
 *
 * Verantwortlich für:
 *  - NimBLE-Init, Scan, Bond-Connect, Auto-Reconnect
 *  - Shutter, Status-Query, Hardware-Info (Modell/FW/Serial)
 *  - RC-Kanal → Shutter (Edge-Detection)
 *  - Peer-Namen in NVS (NimBLE speichert keine Namen)
 */
class Camera {
public:
  // =========================================================================
  // Lifecycle
  // =========================================================================
  Camera();
  ~Camera();

  /** NimBLE initialisieren (einmal in setup()). */
  bool begin();

  /** Verbose Serial (Notify/HEX, Assembler) – gekoppelt an appDebug. */
  void setDebug(bool on) { debugEnabled = on; }
  bool isDebug() const   { return debugEnabled; }

  // =========================================================================
  // Scan & Verbindung
  // =========================================================================
  /** BLE-Scan; erkennt FEA6 oder Name „GoPro…“. */
  bool scan(uint32_t timeoutMs = 5000);

  /** Verbinden mit zuletzt gescanntem Gerät. */
  bool connect();

  /** Verbinden über Bond-Store (Index 0…n-1), ohne Scan. */
  bool connectBonded(int index = 0);

  /** Bond zuerst, sonst Scan + Connect. */
  bool connectAuto(uint32_t scanTimeoutMs = 5000);

  void disconnect();

  /**
   * Non-blocking: Auto-Reconnect + periodische Status-Abfrage.
   * In loop() aufrufen.
   */
  void update();

  // =========================================================================
  // Verbindungsstatus
  // =========================================================================
  bool isConnected() const { return connected; }
  bool isEncrypted() const { return encrypted; }

  // =========================================================================
  // Live-Status (aus Query 0x13 / GP-0077)
  // =========================================================================
  uint8_t  getBatteryPercent() const        { return batteryPercent; }
  uint8_t  getBatteryBars() const           { return batteryBars; }
  bool     isEncoding() const               { return encodingActive; }
  bool     isSystemBusy() const             { return systemBusy; }
  uint32_t getRemainingVideoSeconds() const { return remainingVideoSeconds; }
  uint32_t getEncodingDurationSeconds() const { return encodingDurationSeconds; }
  uint32_t getSdRemaining() const            { return sdRemaining; }
  uint32_t getSdCapacity() const             { return sdCapacity; }
  uint8_t  getVideoResolution() const        { return videoResolution; }
  uint8_t  getFramesPerSecond() const        { return framesPerSecond; }
  const char* videoResolutionLabel() const;
  const char* framesPerSecondLabel() const;

  // =========================================================================
  // Hardware-Info (Command 0x3C)
  // =========================================================================
  const std::string& getModelName() const       { return modelName; }
  const std::string& getFirmwareVersion() const { return firmwareVersion; }
  const std::string& getSerialNumber() const    { return serialNumber; }
  uint8_t            getModelNumber() const     { return modelNumber; }

  // =========================================================================
  // GoPro-Befehle
  // =========================================================================
  bool shutter(bool on);
  bool queryStatus();
  bool querySettings();  // Resolution + FPS (Setting 2/3)
  bool queryHardwareInfo();
  bool querySingleStatus(const uint8_t queryId);
  bool querySingleSetting(const uint8_t queryId);
  /** Generisches Setting setzen (Open GoPro Change Setting). statusOut: 0=OK */
  bool setSetting(uint8_t settingId, const uint8_t* value, uint8_t valueLen,
                  uint8_t* statusOut = nullptr, uint32_t timeoutMs = 3000);

  // =========================================================================
  // RC → Shutter
  // =========================================================================
  /** Edge-Detection + Thresholds aus config.h. true = Shutter ausgelöst. */
  bool     applyRcShutter(uint16_t rcValue);
  int8_t   getLastRcShutterState() const { return lastRcShutterState; }  // -1/0/1
  uint16_t getLastRcValue() const        { return lastRcValue; }

  // =========================================================================
  // Bonds & Debug
  // =========================================================================
  void printBonds();
  void printChannels();
  bool deleteAllBonds();
  bool deleteBond(int index);

  // =========================================================================
  // Peer-Namen (NVS)
  // =========================================================================
  void        rememberPeerName(const std::string& addr, const std::string& name);
  std::string getPeerName(const std::string& addr) const;
  std::string getLastPeerName() const { return lastPeerName; }

  NimBLEClient* getClient() { return client; }

private:
  // =========================================================================
  // Private Methoden
  // =========================================================================
  void loadNameStore();
  void saveNameStore();

  bool waitForFlag(volatile bool& flag, uint32_t timeoutMs);
  bool waitForCommandResponse(uint32_t timeoutMs = 3000);
  bool setupNotifications();
  bool sendCommand(const uint8_t* data, size_t len);
  void parseQueryResponse(uint8_t* data, size_t length);
  void handleCommandResponse(uint8_t* data, size_t length);  // GP-0073 inkl. 0x3C
  void handleSettingResponse(uint8_t* data, size_t length);  // GP-0075
  bool finishConnect();  // gemeinsamer Teil nach client->connect()

  /**
   * Open GoPro Packetization (Start + Continuation).
   * feed() liefert true, wenn die Message vollständig ist.
   * out: Legacy-Format [len-byte][message…] wie bisherige Einzelpakete.
   */
  struct MsgAssembler {
    static const size_t kMax = 512;
    uint8_t  buf[kMax] = {};
    size_t   expected = 0;
    size_t   got = 0;
    bool     assembling = false;

    void reset() { expected = 0; got = 0; assembling = false; }
    bool feed(const uint8_t* pkt, size_t pktLen, uint8_t* out, size_t& outLen);
  };

  MsgAssembler cmdAssembler;    // GP-0073
  MsgAssembler queryAssembler;  // GP-0077
  MsgAssembler settingAssembler; // GP-0075

  static std::string uuidToStr(const NimBLEUUID& uuid);

  // =========================================================================
  // BLE-Objekte
  // =========================================================================
  NimBLEAdvertisedDevice* device = nullptr;
  NimBLEClient*           client = nullptr;
  NimBLEUUID              goproUUID = NimBLEUUID(GoProBle::SERVICE);
  std::map<std::string, NimBLERemoteCharacteristic*> characteristics;

  // =========================================================================
  // Verbindungsflags / Debug
  // =========================================================================
  bool connected = false;
  bool encrypted = false;
  bool bonded    = false;
  bool wantConnected = false;  // Auto-Reconnect aktiv
  bool debugEnabled = false;   // verbose BLE Serial (appDebug)

  // =========================================================================
  // Live-Status
  // =========================================================================
  uint8_t  batteryPercent = 0;
  uint8_t  batteryBars = 0;
  bool     encodingActive = false;
  bool     systemBusy = false;
  uint32_t remainingVideoSeconds = 0;
  uint32_t encodingDurationSeconds = 0;
  uint32_t sdRemaining = 0;
  uint32_t sdCapacity = 0;   // Status 117, KB
  uint8_t  videoResolution = 0;   // Setting 2 option ID
  uint8_t  framesPerSecond = 0;   // Setting 3 option ID

  // =========================================================================
  // Hardware-Info
  // =========================================================================
  uint8_t     modelNumber = 0;
  std::string modelName;
  std::string firmwareVersion;
  std::string serialNumber;

  // =========================================================================
  // Auto-Reconnect / Status-Poll
  // =========================================================================
  uint32_t lastReconnectAttempt = 0;
  uint32_t lastStatusQuery = 0;
  static const uint32_t RECONNECT_INTERVAL_MS    = 5000;
  static const uint32_t STATUS_QUERY_INTERVAL_MS = 2000;

  // =========================================================================
  // RC-Shutter
  // =========================================================================
  int8_t   lastRcShutterState = -1;  // -1 unbekannt, 0 OFF, 1 ON
  uint16_t lastRcValue = 0;

  // =========================================================================
  // Peer-Namen
  // =========================================================================
  std::map<std::string, std::string> peerNames;
  std::string lastPeerName;
  std::string lastPeerAddr;

  // =========================================================================
  // Command-Response (GP-0073)
  // =========================================================================
  volatile bool    cmdResponseReceived = false;
  volatile uint8_t lastCmdId = 0;
  volatile uint8_t lastCmdStatus = 0xFF;

  // Setting Change Response (GP-0075)
  volatile bool    settingResponseReceived = false;
  volatile uint8_t lastSettingId = 0;
  volatile uint8_t lastSettingStatus = 0xFF;
  volatile bool    settingsQueryReceived = false;  // Query 0x12 fertig

  // =========================================================================
  // Callback-Zugriff
  // =========================================================================
  friend class CameraClientCallbacks;
  friend void cameraNotifyCallback(NimBLERemoteCharacteristic* c,
                                   uint8_t* data, size_t len, bool isNotify);

  static Camera* instance;
};

#endif
