#pragma once

#include <NimBLEDevice.h>
#include <map>
#include <string>

#include "Camera.h"
#include "GoProProtocol.h"
#include "MsgAssembler.h"

// Backward-compatible aliases for the BLE UUID names used by Esp32CamBridge.
// The actual protocol definitions live in GoProProtocol.h.
namespace GoProBle {
  static constexpr const char* SERVICE      = GoProProtocol::Ble::SERVICE;
  static constexpr const char* CMD_REQ      = GoProProtocol::Ble::CMD_REQ;
  static constexpr const char* CMD_RSP      = GoProProtocol::Ble::CMD_RSP;
  static constexpr const char* SETTINGS     = GoProProtocol::Ble::SETTINGS;
  static constexpr const char* SETTINGS_RSP = GoProProtocol::Ble::SETTINGS_RSP;
  static constexpr const char* QUERY_REQ    = GoProProtocol::Ble::QUERY_REQ;
  static constexpr const char* QUERY_RSP    = GoProProtocol::Ble::QUERY_RSP;
}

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
  bool connectBondedTryAll();
  int  getNumBonds() const;
  bool connectAuto(uint32_t scanTimeoutMs = 5000);
  void disconnect();
  void update();

  bool isConnected() const { return connected_; }
  bool isEncrypted() const { return encrypted_; }

  Camera& camera() { return cam_; }
  const Camera& camera() const { return cam_; }

  bool shutter(bool on);
  bool queryStatus();
  bool registerStatusUpdates();
  bool querySettings();
  bool registerSettingUpdates();
  bool queryHardwareInfo();
  bool queryAvailablePresets();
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
  bool presetsQueried_ = false;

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
