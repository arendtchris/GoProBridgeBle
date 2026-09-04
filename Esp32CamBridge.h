#pragma once

#include <NimBLEDevice.h>
#include <map>
#include <string>

#include "Camera.h"
#include "MsgAssembler.h"

/**
 * Open GoPro BLE UUIDs (Service FEA6)
 */
namespace GoProBle {
  static constexpr const char* SERVICE      = "FEA6";
  static constexpr const char* CMD_REQ      = "b5f90072-aa8d-11e3-9046-0002a5d5c51b";
  static constexpr const char* CMD_RSP      = "b5f90073-aa8d-11e3-9046-0002a5d5c51b";
  static constexpr const char* SETTINGS     = "b5f90074-aa8d-11e3-9046-0002a5d5c51b";
  static constexpr const char* SETTINGS_RSP = "b5f90075-aa8d-11e3-9046-0002a5d5c51b";
  static constexpr const char* QUERY_REQ    = "b5f90076-aa8d-11e3-9046-0002a5d5c51b";
  static constexpr const char* QUERY_RSP    = "b5f90077-aa8d-11e3-9046-0002a5d5c51b";
}

/**
 * Esp32CamBridge – BLE/GATT Schicht + öffentliche API
 *
 * Camera liefert Payloads und parst Responses.
 * Pro Notify-Characteristic ein MsgAssembler.
 */
class Esp32CamBridge {
public:
  Esp32CamBridge();
  ~Esp32CamBridge();

  bool begin();
  void setDebug(bool on);
  bool isDebug() const { return debugEnabled_; }

  bool scan(uint32_t timeoutMs = 5000);
  bool connect();
  bool connectBonded(int index = 0);
  /** Alle Bonds der Reihe nach versuchen. */
  bool connectBondedTryAll();
  int  getNumBonds() const;
  bool connectAuto(uint32_t scanTimeoutMs = 5000);
  void disconnect();
  void update();

  bool isConnected() const { return connected_; }
  bool isEncrypted() const { return encrypted_; }

  /** GoPro-Datenmodell / Parser – Getter direkt an camera() nutzen */
  Camera& camera() { return cam_; }
  const Camera& camera() const { return cam_; }

  // BLE-Commands (Payload von Camera, Write hier)
  bool shutter(bool on);
  bool queryStatus();
  bool registerStatusUpdates();
  bool querySettings();
  bool queryHardwareInfo();
  bool querySingleStatus(uint8_t queryId);
  bool querySingleSetting(uint8_t queryId);
  bool setSetting(uint8_t settingId, const uint8_t* value, uint8_t valueLen,
                  uint8_t* statusOut = nullptr, uint32_t timeoutMs = 3000);

  bool applyRcShutter(uint16_t rcValue);
  int8_t   getLastRcShutterState() const { return lastRcShutterState_; }
  uint16_t getLastRcValue() const        { return lastRcValue_; }

  void printBonds();
  void printChannels();
  bool deleteAllBonds();
  bool deleteBond(int index);

  void        rememberPeerName(const std::string& addr, const std::string& name);
  std::string getPeerName(const std::string& addr) const;
  std::string getLastPeerName() const { return lastPeerName_; }


private:
  void loadNameStore();
  void saveNameStore();
  bool waitForFlag(volatile bool& flag, uint32_t timeoutMs);
  bool waitForCommandResponse(uint32_t timeoutMs = 3000);
  bool setupNotifications();
  bool writeChar(const char* uuid, const uint8_t* data, size_t len, bool response = true);
  bool sendCommand(const uint8_t* data, size_t len);
  bool finishConnect();

  static std::string uuidToStr(const NimBLEUUID& uuid);

  Camera cam_;

  MsgAssembler cmdAssembler_;
  MsgAssembler queryAssembler_;
  MsgAssembler settingAssembler_;

  NimBLEAdvertisedDevice* device_ = nullptr;
  NimBLEClient*           client_ = nullptr;
  NimBLEUUID              goproUUID_ = NimBLEUUID(GoProBle::SERVICE);
  std::map<std::string, NimBLERemoteCharacteristic*> characteristics_;

  volatile bool connected_ = false;
  volatile bool encrypted_ = false;
  volatile bool bonded_ = false;
  bool wantConnected_ = false;
  bool debugEnabled_ = false;

  uint32_t lastReconnectAttempt_ = 0;
  uint32_t lastStatusQuery_ = 0;
  static const uint32_t RECONNECT_INTERVAL_MS    = 5000;
  static const uint32_t STATUS_QUERY_INTERVAL_MS = 2000;

  int8_t   lastRcShutterState_ = -1;
  uint16_t lastRcValue_ = 0;

  std::map<std::string, std::string> peerNames_;
  std::string lastPeerName_;
  std::string lastPeerAddr_;

  friend class BridgeClientCallbacks;
  friend class BridgeScanCallbacks;
  friend void bridgeNotifyCallback(NimBLERemoteCharacteristic* c,
                                   uint8_t* data, size_t len, bool isNotify);

  static Esp32CamBridge* instance_;
};
