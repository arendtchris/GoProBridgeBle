#include "BlackmagicBle.h"

#include "BlackmagicProtocol.h"

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

BlackmagicBle *BlackmagicBle::instance_ = nullptr;

class BlackmagicBle::ClientCallbacks : public NimBLEClientCallbacks
{
public:
  explicit ClientCallbacks(BlackmagicBle *owner) : owner_(owner) {}

  void onConnect(NimBLEClient *) override
  {
    if (owner_)
      owner_->onConnected();
  }

  void onDisconnect(NimBLEClient *, int reason) override
  {
    if (owner_)
      owner_->onDisconnected(reason);
  }

  void onPassKeyEntry(NimBLEConnInfo &info) override
  {
    Serial.println();
    Serial.println("[Blackmagic] Pairing PIN requested.");
    Serial.println("[Blackmagic] Enter the six-digit PIN shown in the camera Bluetooth menu:");

    // The BLE host waits for this callback. Read directly from the serial
    // monitor here because the connect call is synchronous in the main loop.
    char digits[7] = {};
    size_t count = 0;
    const uint32_t started = millis();
    while (count < 6 && millis() - started < 60000)
    {
      while (Serial.available() && count < 6)
      {
        const char c = static_cast<char>(Serial.read());
        if (c >= '0' && c <= '9')
          digits[count++] = c;
        else if (c == '\n' || c == '\r')
          break;
      }
      if (count < 6)
        delay(10);
    }

    if (count != 6)
    {
      Serial.println("[Blackmagic] PIN entry timed out; pairing aborted.");
      return;
    }

    const uint32_t pin = static_cast<uint32_t>(strtoul(digits, nullptr, 10));
    NimBLEDevice::injectPassKey(info, pin);
    Serial.println("[Blackmagic] PIN submitted.");
  }

  void onAuthenticationComplete(NimBLEConnInfo &info) override
  {
    if (owner_)
      owner_->onAuthenticationComplete(info.isEncrypted(), info.isBonded());
  }

private:
  BlackmagicBle *owner_;
};

class BlackmagicBle::ScanCallbacks : public NimBLEScanCallbacks
{
public:
  explicit ScanCallbacks(BlackmagicBle *owner) : owner_(owner) {}

  void onResult(const NimBLEAdvertisedDevice *advertisedDevice) override
  {
    if (!owner_ || !advertisedDevice)
      return;

    if (advertisedDevice->isAdvertisingService(
            NimBLEUUID(BlackmagicProtocol::Ble::CAMERA_SERVICE)))
    {
      owner_->device_ = const_cast<NimBLEAdvertisedDevice *>(advertisedDevice);
      Serial.printf("[Blackmagic] Found camera: %s\n",
                    advertisedDevice->getAddress().toString().c_str());
      NimBLEDevice::getScan()->stop();
    }
  }

private:
  BlackmagicBle *owner_;
};

BlackmagicBle::BlackmagicBle(Blackmagic &camera) : camera_(camera)
{
  instance_ = this;
}

BlackmagicBle::~BlackmagicBle()
{
  disconnect();
  if (client_)
  {
    NimBLEDevice::deleteClient(client_);
    client_ = nullptr;
  }
  if (instance_ == this)
    instance_ = nullptr;
}

bool BlackmagicBle::begin()
{
  if (!NimBLEDevice::getScan())
    return false;

  wantConnected_ = true;
  NimBLEDevice::setSecurityAuth(BLE_SM_PAIR_AUTHREQ_BOND | BLE_SM_PAIR_AUTHREQ_MITM);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_KEYBOARD_ONLY);
  NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

  Serial.println("[Blackmagic] BLE transport ready (NimBLE stack already initialized).");
  return true;
}

bool BlackmagicBle::scan(uint32_t timeoutMs)
{
  device_ = nullptr;
  wantConnected_ = true;
  NimBLEScan *scanner = NimBLEDevice::getScan();
  if (!scanner)
    return false;

  scanner->setScanCallbacks(new ScanCallbacks(this), false);
  scanner->setActiveScan(true);
  scanner->setInterval(45);
  scanner->setWindow(15);
  lastScanAttempt_ = millis();
  scanner->start(timeoutMs, false);
  Serial.printf("[Blackmagic] Scanning for camera service (%lu ms)…\n",
                static_cast<unsigned long>(timeoutMs));
  return true;
}

bool BlackmagicBle::waitForFlag(volatile bool &flag, uint32_t timeoutMs)
{
  const uint32_t started = millis();
  while (!flag && millis() - started < timeoutMs)
    delay(10);
  return flag;
}

bool BlackmagicBle::connect()
{
  if (!device_)
    return false;
  const NimBLEAddress address = device_->getAddress();
  device_ = nullptr;
  return connectAddress(address);
}

bool BlackmagicBle::connectBonded(int index)
{
  const int count = NimBLEDevice::getNumBonds();
  if (index < 0 || index >= count)
  {
    Serial.printf("[Blackmagic] Invalid bond index %d (0…%d).\n",
                  index, count > 0 ? count - 1 : 0);
    return false;
  }
  wantConnected_ = true;
  return connectAddress(NimBLEDevice::getBondedAddress(index));
}

bool BlackmagicBle::connectAddress(const NimBLEAddress &address)
{
  if (client_ && client_->isConnected())
    return true;

  if (!client_)
  {
    client_ = NimBLEDevice::createClient();
    if (!client_)
      return false;
    client_->setClientCallbacks(new ClientCallbacks(this), false);
  }

  connected_ = encrypted_ = bonded_ = false;
  controlTx_ = controlRx_ = timecode_ = cameraStatus_ = nullptr;
  deviceName_ = protocolVersion_ = nullptr;

  Serial.printf("[Blackmagic] Connecting to %s…\n", address.toString().c_str());
  if (!client_->connect(address))
  {
    Serial.println("[Blackmagic] GATT connection failed.");
    return false;
  }

  if (!waitForFlag(connected_, 5000))
  {
    Serial.println("[Blackmagic] Connection callback timed out.");
    return false;
  }

  // This starts or resumes SMP pairing. For a first pairing, the callback
  // asks for the six-digit code shown by the camera.
  if (!client_->secureConnection())
  {
    Serial.println("[Blackmagic] secureConnection() did not complete immediately.");
  }

  if (!waitForFlag(encrypted_, 15000))
  {
    Serial.println("[Blackmagic] Link is not encrypted. Check PIN and camera pairing state.");
    client_->disconnect();
    return false;
  }

  if (!discoverCharacteristics() || !subscribeCharacteristics())
  {
    client_->disconnect();
    return false;
  }

  wantConnected_ = true;

  // Read standard device information when the camera exposes it.
  NimBLERemoteService *deviceInfo =
      client_->getService(NimBLEUUID(BlackmagicProtocol::Ble::DEVICE_INFORMATION_SERVICE));
  if (deviceInfo)
  {
    NimBLERemoteCharacteristic *manufacturer =
        deviceInfo->getCharacteristic(NimBLEUUID(BlackmagicProtocol::Ble::MANUFACTURER));
    NimBLERemoteCharacteristic *model =
        deviceInfo->getCharacteristic(NimBLEUUID(BlackmagicProtocol::Ble::MODEL));
    std::string manufacturerText;
    std::string modelText;
    if (manufacturer && manufacturer->canRead())
    {
      const NimBLEAttValue value = manufacturer->readValue();
      if (value.size())
        manufacturerText.assign(reinterpret_cast<const char *>(value.data()), value.size());
    }
    if (model && model->canRead())
    {
      const NimBLEAttValue value = model->readValue();
      if (value.size())
        modelText.assign(reinterpret_cast<const char *>(value.data()), value.size());
    }
    if (!modelText.empty())
      camera_.setDeviceInfo(modelText, "", "");
    Serial.printf("[Blackmagic] Manufacturer: %s | Model: %s\n",
                  manufacturerText.empty() ? "unknown" : manufacturerText.c_str(),
                  modelText.empty() ? camera_.getModelName().c_str() : modelText.c_str());
  }

  Serial.println("[Blackmagic] Connected, encrypted and subscribed.");
  return true;
}

bool BlackmagicBle::discoverCharacteristics()
{
  if (!client_ || !client_->isConnected())
    return false;

  client_->getServices(true);
  NimBLERemoteService *service =
      client_->getService(NimBLEUUID(BlackmagicProtocol::Ble::CAMERA_SERVICE));
  if (!service)
  {
    Serial.println("[Blackmagic] Camera Control service not found.");
    return false;
  }

  controlTx_ = service->getCharacteristic(
      NimBLEUUID(BlackmagicProtocol::Ble::OUTGOING_CAMERA_CONTROL));
  controlRx_ = service->getCharacteristic(
      NimBLEUUID(BlackmagicProtocol::Ble::INCOMING_CAMERA_CONTROL));
  timecode_ = service->getCharacteristic(
      NimBLEUUID(BlackmagicProtocol::Ble::TIMECODE));
  cameraStatus_ = service->getCharacteristic(
      NimBLEUUID(BlackmagicProtocol::Ble::CAMERA_STATUS));
  deviceName_ = service->getCharacteristic(
      NimBLEUUID(BlackmagicProtocol::Ble::DEVICE_NAME));
  protocolVersion_ = service->getCharacteristic(
      NimBLEUUID(BlackmagicProtocol::Ble::PROTOCOL_VERSION));

  if (!controlTx_ || !controlRx_ || !cameraStatus_)
  {
    Serial.println("[Blackmagic] Required Camera Control characteristics missing.");
    return false;
  }
  return true;
}

bool BlackmagicBle::subscribeCharacteristics()
{
  if (controlRx_ && controlRx_->canNotify() &&
      !controlRx_->subscribe(true, notificationCallback, true))
  {
    Serial.println("[Blackmagic] Incoming Camera Control subscription failed.");
    return false;
  }

  if (cameraStatus_ && cameraStatus_->canNotify() &&
      !cameraStatus_->subscribe(true, notificationCallback, true))
  {
    Serial.println("[Blackmagic] Camera Status subscription failed.");
    return false;
  }

  if (timecode_ && timecode_->canNotify() &&
      !timecode_->subscribe(true, notificationCallback, true))
  {
    Serial.println("[Blackmagic] Timecode subscription failed.");
    return false;
  }

  return true;
}

void BlackmagicBle::notificationCallback(
    NimBLERemoteCharacteristic *characteristic, uint8_t *data,
    size_t length, bool)
{
  if (!instance_ || !characteristic || !data || length == 0)
    return;

  const NimBLEUUID uuid = characteristic->getUUID();
  if (uuid.equals(NimBLEUUID(BlackmagicProtocol::Ble::CAMERA_STATUS)))
  {
    instance_->camera_.onCameraStatusNotification(data[0]);
    Serial.printf("[Blackmagic] Camera status: 0x%02X\n", data[0]);
    return;
  }

  if (uuid.equals(NimBLEUUID(BlackmagicProtocol::Ble::TIMECODE)))
  {
    if (!instance_->camera_.onTimecodeNotification(data, length))
      Serial.println("[Blackmagic] Invalid timecode notification.");
    return;
  }

  if (uuid.equals(NimBLEUUID(BlackmagicProtocol::Ble::INCOMING_CAMERA_CONTROL)))
  {
    Serial.printf("[Blackmagic] Camera Control RX (%u bytes):", (unsigned)length);
    for (size_t i = 0; i < length; ++i)
      Serial.printf(" %02X", data[i]);
    Serial.println();
  }
}

bool BlackmagicBle::writeCharacteristic(const char *uuid, const uint8_t *data,
                                        size_t length, bool response)
{
  if (!isConnected() || !data || length == 0)
    return false;

  NimBLERemoteCharacteristic *characteristic = nullptr;
  if (strcmp(uuid, BlackmagicProtocol::Ble::OUTGOING_CAMERA_CONTROL) == 0)
    characteristic = controlTx_;
  else if (strcmp(uuid, BlackmagicProtocol::Ble::CAMERA_STATUS) == 0)
    characteristic = cameraStatus_;

  return characteristic && characteristic->canWrite() &&
         characteristic->writeValue(data, length, response);
}

bool BlackmagicBle::setCameraPower(bool on)
{
  const uint8_t value = on ? BlackmagicProtocol::CameraStatus::POWER_ON : 0x00;
  return writeCharacteristic(BlackmagicProtocol::Ble::CAMERA_STATUS, &value, 1, true);
}

bool BlackmagicBle::sendControlMessage(
    uint8_t destination, uint8_t category, uint8_t parameter,
    uint8_t dataType, uint8_t operation, const uint8_t *data,
    uint8_t dataLength)
{
  uint8_t packet[BlackmagicProtocol::CONTROL_MAX_PACKET_SIZE] = {};
  const size_t length = camera_.buildControlMessage(
      destination, category, parameter, dataType, operation,
      data, dataLength, packet, sizeof(packet));
  if (!length)
    return false;
  return writeCharacteristic(BlackmagicProtocol::Ble::OUTGOING_CAMERA_CONTROL,
                             packet, length, true);
}

void BlackmagicBle::onConnected()
{
  connected_ = true;
}

void BlackmagicBle::onDisconnected(int reason)
{
  connected_ = encrypted_ = bonded_ = false;
  controlTx_ = controlRx_ = timecode_ = cameraStatus_ = nullptr;
  deviceName_ = protocolVersion_ = nullptr;
  Serial.printf("[Blackmagic] Disconnected (reason=%d).\n", reason);
}

void BlackmagicBle::onAuthenticationComplete(bool encrypted, bool bonded)
{
  encrypted_ = encrypted;
  bonded_ = bonded;
  Serial.printf("[Blackmagic] Authentication: encrypted=%s bonded=%s\n",
                encrypted ? "yes" : "no", bonded ? "yes" : "no");
}

void BlackmagicBle::disconnect()
{
  wantConnected_ = false;
  device_ = nullptr;
  if (client_ && client_->isConnected())
    client_->disconnect();
}

void BlackmagicBle::update()
{
  if (device_ && !isConnected())
  {
    connect();
    return;
  }

  if (!isConnected() && wantConnected_ &&
      millis() - lastScanAttempt_ > 5000 &&
      !NimBLEDevice::getScan()->isScanning())
  {
    scan(10000);
  }
}

void BlackmagicBle::printStatus() const
{
  Serial.println("--- Blackmagic BLE ---");
  Serial.printf("  connected : %s\n", connected_ ? "yes" : "no");
  Serial.printf("  encrypted : %s\n", encrypted_ ? "yes" : "no");
  Serial.printf("  bonded    : %s\n", bonded_ ? "yes" : "no");
  Serial.printf("  client    : %s\n", client_ ? "yes" : "no");
  Serial.printf("  camera    : %s\n", camera_.getModelName().c_str());
  Serial.printf("  ready     : %s\n", camera_.isCameraReady() ? "yes" : "no");
}
