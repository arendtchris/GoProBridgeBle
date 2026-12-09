#pragma once

#include <NimBLEDevice.h>
#include <map>
#include <string>

#include "ICamera.h"
#include "Blackmagic.h"
#include "BlackmagicBle.h"
#include "Camera.h"
#include "GoProProtocol.h"
#include "MsgAssembler.h"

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
  // Bereitet die Bridge-Instanz vor und registriert sie für BLE-Callbacks.
  Esp32CamBridge();
  // Trennt BLE-Verbindungen und gibt von der Bridge belegte Ressourcen frei.
  ~Esp32CamBridge();

  // Initialisiert den NimBLE-Stack und die Peer-Namensablage.
  bool begin();

  // Sucht nach GoPro-Geräten und aktualisiert die Auswahl.
  bool scan(uint32_t timeoutMs = 5000);
  // Verbindet sich mit dem aktuell ausgewählten Gerät.
  bool connect();
  // Verbindet sich mit dem Bond am angegebenen Index.
  bool connectBonded(int index = 0);
 
  // Liefert die Anzahl gespeicherter BLE-Bonds.
  int  getNumBonds() const;

  // Trennt BLE und setzt den Verbindungszustand zurück.
  void disconnect();
  // Führt periodische Verbindungs- und Statusarbeiten aus.
  void update();

  // Meldet, ob eine Kamera-BLE-Verbindung besteht.
  bool isConnected() const { return useBlackmagic_ ? blackmagicBle_.isConnected() : connected_; }
  // Meldet, ob die BLE-Verbindung verschlüsselt ist.
  bool isEncrypted() const { return useBlackmagic_ ? blackmagicBle_.isEncrypted() : encrypted_; }

  // Liefert den veränderbaren Kamera-Zustand und dessen Protokollfunktionen.
  ICamera& camera() { return useBlackmagic_ ? static_cast<ICamera&>(blackmagicCamera_) : static_cast<ICamera&>(cam_); }
  // Protocol-specific access for GoPro commands (presets, setting IDs and waiters).
  Camera& goproCamera() { return cam_; }
  const Camera& goproCamera() const { return cam_; }
  const ICamera& camera() const { return useBlackmagic_ ? static_cast<const ICamera&>(blackmagicCamera_) : static_cast<const ICamera&>(cam_); }

  // Schaltet den Kamera-Auslöser und wartet auf die BLE-Bestätigung.
  bool shutter(bool on);
  // Fragt die aktuellen Kamera-Statuswerte ab.
  bool queryStatus();
  // Registriert Statusbenachrichtigungen der Kamera.
  bool registerStatusUpdates();
  // Fragt die aktuellen Einstellungswerte ab.
  bool querySettings();
  // Registriert Einstellungsbenachrichtigungen der Kamera.
  bool registerSettingUpdates();
  // Fragt Modell-, Firmware- und Seriennummerinformationen ab.
  bool queryHardwareInfo();
  // Fragt verfügbare Preset-Gruppen und Presets ab.
  bool queryAvailablePresets();
  // Fragt einen einzelnen Statuswert anhand seiner Protokoll-ID ab.
  bool querySingleStatus(uint8_t queryId);
  // Fragt einen einzelnen Einstellungswert anhand seiner Protokoll-ID ab.
  bool querySingleSetting(uint8_t queryId);
  // Fragt unterstützte Werte einer Einstellung ab.
  bool querySettingCapabilities(uint8_t settingId);
  // Lädt ein gespeichertes Preset anhand seines Listenindex.
  bool loadPreset(uint8_t index);
  // Setzt einen Einstellungswert und liefert bei Bedarf den detaillierten Status.
  bool setSetting(uint8_t settingId, const uint8_t* value, uint8_t valueLen,
                  uint8_t* statusOut = nullptr, uint32_t timeoutMs = 3000);

  // Übersetzt einen USER-Modus-Wechsel in eine Shutter-Aktion.
  bool applyUserModeShutter(bool active);
  bool setBlackmagicPower(bool on) { return useBlackmagic_ && blackmagicBle_.setCameraPower(on); }
  bool sendBlackmagicControl(uint8_t destination, uint8_t category, uint8_t parameter,
                             uint8_t dataType, uint8_t operation,
                             const uint8_t* data, uint8_t dataLength) {
    return useBlackmagic_ && blackmagicBle_.sendControlMessage(destination, category, parameter,
                                                               dataType, operation, data, dataLength);
  }

  // Gibt gespeicherte BLE-Bonds im Terminal aus.
  void printBonds();
  
  /** BLE-/Bridge-Status auf Serial ausgeben. */
  void printStatus() const;

  // Löscht alle gespeicherten BLE-Bonds.
  bool deleteAllBonds();
  // Löscht den Bond am angegebenen Index.
  bool deleteBond(int index);

  // Speichert einen Anzeigenamen für eine BLE-Peer-Adresse.
  void        rememberPeerName(const std::string& addr, const std::string& name);
  // Liefert den bekannten Anzeigenamen einer Adresse oder einen leeren String.
  std::string getPeerName(const std::string& addr) const;
  // Liefert den zuletzt ermittelten Peer-Namen.
  std::string getLastPeerName() const { return lastPeerName_; }

private:
  static constexpr size_t CMD_BUFFER_SIZE = 32;

  // Wartet begrenzt auf ein von einem BLE-Callback gesetztes Flag.
  bool waitForFlag(volatile bool& flag, uint32_t timeoutMs);
  // Wartet auf die Antwort des zuletzt gesendeten BLE-Kommandos.
  bool waitForCommandResponse(uint32_t timeoutMs = 3000);
  // Aktiviert die Notifications auf den benötigten BLE-Characteristics.
  bool setupNotifications();
  // Schreibt Daten auf eine Characteristic anhand ihrer UUID.
  bool writeChar(const char* uuid, const uint8_t* data, size_t len, bool response = true);
  // Sendet einen vollständigen BLE-Kommando-Payload.
  bool sendCommand(const uint8_t* data, size_t len);
  // Hält die Session-5-Verbindung durch periodische BLE-Kommandos aktiv.
  bool sendSession5KeepAlive();
  // Prüft die Verbindung und initialisiert Kamera-Notifications und Abfragen.
  bool finishConnect();

  // Formatiert eine NimBLE-UUID für Vergleiche und Protokollausgaben.
  static std::string uuidToStr(const NimBLEUUID& uuid);

  static String peerKey(const String& addr);

  Camera cam_;
  Blackmagic blackmagicCamera_;
  BlackmagicBle blackmagicBle_;
  bool useBlackmagic_ = false;
  MsgAssembler msgAssembler_;
  uint8_t cmdBuf_[CMD_BUFFER_SIZE] = {};

  NimBLEAdvertisedDevice* device_ = nullptr;
  NimBLEClient*           client_ = nullptr;
  NimBLEUUID              goproUUID_ = NimBLEUUID(GoProBle::SERVICE);
  std::map<std::string, NimBLERemoteCharacteristic*> characteristics_;

  volatile bool connected_ = false;
  volatile bool encrypted_ = false;
  volatile bool bonded_ = false;
  bool wantConnected_ = false;
  bool presetsQueried_ = false;

  uint32_t lastReconnectAttempt_ = 0;
  uint32_t lastStatusQuery_ = 0;
  uint32_t lastSession5KeepAlive_ = 0;
  static const uint32_t RECONNECT_INTERVAL_MS        = 5000;
  static const uint32_t STATUS_QUERY_INTERVAL_MS     = 2000;
  static const uint32_t SESSION5_KEEP_ALIVE_INTERVAL_MS = 3000;

  int8_t lastUserModeShutterState_ = -1;

  std::map<std::string, std::string> peerNames_;
  std::string lastPeerName_;
  std::string lastPeerAddr_;
  std::string  bondedAddr_ = "c2:5f:f4:3e:f4:a8";

  static std::string peerKey(const std::string& addr);

  friend class BridgeClientCallbacks;
  friend class BridgeScanCallbacks;
  // Verarbeitet eingehende BLE-Notifications und leitet sie an die Kamera weiter.
  friend void bridgeNotifyCallback(NimBLERemoteCharacteristic* c, uint8_t* data, size_t len, bool isNotify);

  static Esp32CamBridge* instance_;
};

static const char* bleDisconnectReasonToStr(int reason)
{
  // NimBLE: HCI-Fehler oft als 0x200 + hci_code
  const int hci = (reason >= 0x200 && reason < 0x300) ? (reason - 0x200) : reason;

  switch (hci) {
    case 0x05: return "Authentication Failure";
    case 0x08: return "Connection Timeout";
    case 0x13: return "Remote User Terminated";
    case 0x16: return "Local Host Terminated";
    case 0x1A: return "Unsupported Remote Feature";
    case 0x3B: return "Unacceptable Connection Parameters";
    case 0x3D: return "Connection Failed to be Established";
    case 0x3E: return "Connection Failed to be Established";
    default:   break;
  }

  switch (reason) {
    case 0x00: return "Success / Unknown";
    case 520:  return "Connection Timeout";           // 0x208
    case 531:  return "Remote User Terminated";       // 0x213
    case 534:  return "Local Host Terminated";        // 0x216
    case 543:  return "Unacceptable Connection Parameters"; // 0x21F
    default:   return "Unknown";
  }
}