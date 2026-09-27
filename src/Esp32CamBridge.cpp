/**
 * Esp32CamBridge.cpp – NimBLE Client, Scan, GATT, Notifies
 */

#include "Esp32CamBridge.h"
#include "AppLog.h"
#include "config.h"

#include <Preferences.h>

Esp32CamBridge *Esp32CamBridge::instance_ = nullptr;

// ---- Client callbacks ----
class BridgeClientCallbacks : public NimBLEClientCallbacks
{
  void onConnect(NimBLEClient * /*c*/) override
  {
    if (Esp32CamBridge::instance_)
    {
      Esp32CamBridge::instance_->connected_ = true;
      Serial.println(">>> onConnect");
    }
  }
  void onDisconnect(NimBLEClient * /*c*/, int reason) override
  {
    if (!Esp32CamBridge::instance_)
      return;
    Esp32CamBridge *b = Esp32CamBridge::instance_;
    b->connected_ = b->encrypted_ = b->bonded_ = false;
    b->presetsQueried_ = false;
    b->lastUserModeShutterState_ = -1;
    b->characteristics_.clear();
    b->msgAssembler_.reset();
    Serial.printf(">>> onDisconnect reason=%d\n", reason);
  }
  void onAuthenticationComplete(NimBLEConnInfo &info) override
  {
    if (!Esp32CamBridge::instance_)
      return;
    Esp32CamBridge *b = Esp32CamBridge::instance_;
    b->encrypted_ = info.isEncrypted();
    b->bonded_ = info.isBonded();
    Serial.println(">>> Authentication complete");
  }
};

class BridgeScanCallbacks : public NimBLEScanCallbacks
{
  void onResult(const NimBLEAdvertisedDevice *advertisedDevice) override
  {
    if (!advertisedDevice)
      return;
    if (advertisedDevice->isAdvertisingService(NimBLEUUID(GoProBle::SERVICE)))
    {
      Esp32CamBridge::instance_->device_ = const_cast<NimBLEAdvertisedDevice *>(advertisedDevice);
    }
  }
};

void bridgeNotifyCallback(NimBLERemoteCharacteristic *characteristic, uint8_t *data, size_t length, bool /*isNotify*/)
{
  Esp32CamBridge *b = Esp32CamBridge::instance_;
  if (!b || !characteristic || !data)
    return;

  //SerialDebug.printf("[BLE NOTIFY] %s\n", characteristic->getUUID().toString().c_str());
  //SerialDebug.printHex(data, length);

  // static: BLE host task stack is small; msg is ~2KB
  static uint8_t msg[MsgAssembler::kMax + 1];
  size_t msgLen = 0;
  const NimBLEUUID uuid = characteristic->getUUID();

  if (!b->msgAssembler_.feed(data, length, msg, msgLen))
    return;

  if (uuid.equals(NimBLEUUID(GoProBle::QUERY_RSP)))
  {
    b->cam_.onQueryResponse(msg, msgLen);
    return;
  }
  if (uuid.equals(NimBLEUUID(GoProBle::CMD_RSP)))
  {
    b->cam_.onCommandResponse(msg, msgLen);
    return;
  }
  if (uuid.equals(NimBLEUUID(GoProBle::SETTINGS_RSP)))
  {
    b->cam_.onSettingResponse(msg, msgLen);
    return;
  }
}
