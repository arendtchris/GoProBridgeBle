#pragma once

#include <NimBLEDevice.h>
#include <stdint.h>
#include <stddef.h>

#include "Blackmagic.h"

// BLE transport for Blackmagic cameras. NimBLEDevice must be initialized by
// the application before begin() is called.
class BlackmagicBle
{
public:
  explicit BlackmagicBle(Blackmagic &camera);
  ~BlackmagicBle();

  bool begin();
  bool scan(uint32_t timeoutMs = 8000);
  bool connect();
  bool connectBonded(int index = 0);
  void disconnect();
  void update();

  bool isConnected() const { return connected_; }
  bool isEncrypted() const { return encrypted_; }
  bool isBonded() const { return bonded_; }

  bool setCameraPower(bool on);
  bool sendControlMessage(uint8_t destination, uint8_t category,
                          uint8_t parameter, uint8_t dataType,
                          uint8_t operation, const uint8_t *data,
                          uint8_t dataLength);

  void printStatus() const;

  // Called by the NimBLE callbacks.
  void onConnected();
  void onDisconnected(int reason);
  void onAuthenticationComplete(bool encrypted, bool bonded);

private:
  class ClientCallbacks;
  class ScanCallbacks;

  bool connectAddress(const NimBLEAddress &address);
  bool discoverCharacteristics();
  bool subscribeCharacteristics();
  bool waitForFlag(volatile bool &flag, uint32_t timeoutMs);
  bool writeCharacteristic(const char *uuid, const uint8_t *data,
                           size_t length, bool response = true);
  static void notificationCallback(NimBLERemoteCharacteristic *characteristic,
                                   uint8_t *data, size_t length, bool isNotify);

  Blackmagic &camera_;
  NimBLEAdvertisedDevice *device_ = nullptr;
  NimBLEClient *client_ = nullptr;
  NimBLERemoteCharacteristic *controlTx_ = nullptr;
  NimBLERemoteCharacteristic *controlRx_ = nullptr;
  NimBLERemoteCharacteristic *timecode_ = nullptr;
  NimBLERemoteCharacteristic *cameraStatus_ = nullptr;
  NimBLERemoteCharacteristic *deviceName_ = nullptr;
  NimBLERemoteCharacteristic *protocolVersion_ = nullptr;

  volatile bool connected_ = false;
  volatile bool encrypted_ = false;
  volatile bool bonded_ = false;
  bool wantConnected_ = false;
  uint32_t lastScanAttempt_ = 0;

  static BlackmagicBle *instance_;
};
