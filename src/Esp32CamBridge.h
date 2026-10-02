#pragma once

#include <NimBLEDevice.h>
#include <map>
#include <string>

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
  // Probiert gespeicherte Bonds der Reihe nach bis zur ersten Verbindung.
  bool connectBondedTryAll();
  // Liefert die Anzahl gespeicherter BLE-Bonds.
  int  getNumBonds() const;
  // Versucht erst gespeicherte Bonds und startet bei Bedarf einen Scan.
  bool connectAuto(uint32_t scanTimeoutMs = 5000);
  // Trennt BLE und setzt den Verbindungszustand zurück.
  void disconnect();
  // Führt periodische Verbindungs- und Statusarbeiten aus.
  void update();

  // Meldet, ob eine Kamera-BLE-Verbindung besteht.
  bool isConnected() const { return connected_; }
  // Meldet, ob die BLE-Verbindung verschlüsselt ist.
  bool isEncrypted() const { return encrypted_; }

  // Liefert den veränderbaren Kamera-Zustand und dessen Protokollfunktionen.
  Camera& camera() { return cam_; }
  // Liefert den Kamera-Zustand nur lesend.
  const Camera& camera() const { return cam_; }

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

  // Gibt gespeicherte BLE-Bonds im Terminal aus.
  void printBonds();
  // Gibt verfügbare BLE-Datenkanäle im Terminal aus.
  void printChannels();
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

  // Lädt zwischengespeicherte Peer-Namen aus dem persistenten Speicher.
  void loadNameStore();
  // Speichert die bekannten Peer-Namen persistent.
  void saveNameStore();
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

  Camera cam_;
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

  friend class BridgeClientCallbacks;
  friend class BridgeScanCallbacks;
  // Verarbeitet eingehende BLE-Notifications und leitet sie an die Kamera weiter.
  friend void bridgeNotifyCallback(NimBLERemoteCharacteristic* c,
                                   uint8_t* data, size_t len, bool isNotify);

  static Esp32CamBridge* instance_;
};
