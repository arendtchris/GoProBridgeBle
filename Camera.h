#pragma once

#include "ICamera.h"
#include "SerialDebug.h"
#include "ProtoBuff.h"
#include "BleWaiter.h"
#include <stdint.h>
#include <string.h>
#include <string>

class Camera : public ICamera
{
public:
  Type getCameraType() const override { return Type::GoPro; }
  static constexpr uint8_t MAX_PRESETS = ProtoBuff::MAX_FLAT_PRESETS;
  static constexpr uint8_t MAX_PRESET_GROUPS = ProtoBuff::MAX_PRESET_GROUPS;
  static constexpr uint8_t MAX_SETTING_CAPABILITIES = 32;

  struct PresetInfo
  {
    int32_t id = 0;
    int32_t groupId = 0;
    int32_t mode = 0;
    int32_t titleId = -1;
    int32_t titleNumber = 0;
    bool userDefined = false;
    char customName[ProtoBuff::MAX_NAME_LEN + 1] = {};
  };

  struct PresetGroupInfo
  {
    int32_t id = 0;
    uint8_t presetCount = 0;
  };

  // Initialisiert den Kamera-Zustand mit den unten angegebenen Standardwerten.
  Camera() = default;

  // Liefert den Akkustand in Prozent.
  uint8_t getBatteryPercent() const override { return batteryPercent_; }
  // Liefert den Akkustand als Balkenwert.
  uint8_t getBatteryBars() const override { return batteryBars_; }
  // Meldet, ob die Kamera gerade aufzeichnet.
  bool isEncoding() const { return encodingActive_; }
  bool isRecording() const override { return encodingActive_; }
  // Meldet, ob die Kamera eine andere Operation ausführt.
  bool isSystemBusy() const override { return systemBusy_; }
  // Meldet, ob die Kamera nur die Legacy-API unterstützt.
  bool isLegacyApi() const { return legacyApi_; }

  // Liefert die geschätzte verbleibende Videoaufnahmezeit in Sekunden.
  uint32_t getRemainingVideoSeconds() const override { return remainingVideoSeconds_; }
  // Liefert die bisherige Dauer der laufenden Aufnahme in Sekunden.
  uint32_t getEncodingDurationSeconds() const override { return encodingDurationSeconds_; }
  // Liefert den geschätzten freien SD-Kartenplatz in der Protokolleinheit.
  uint32_t getSdRemaining() const override { return sdRemaining_; }
  // Liefert die SD-Kapazität in der Protokolleinheit.
  uint32_t getSdCapacity() const override { return sdCapacity_; }
  // Liefert die eingestellte Videoauflösungs-ID.
  uint8_t getVideoResolution() const override { return videoResolution_; }
  // Liefert die eingestellte Bildraten-ID.
  uint8_t getFramesPerSecond() const override { return framesPerSecond_; }
  uint8_t getVideoLens() const { return videoLens_; }
  uint8_t getHypersmooth() const { return hypersmooth_; }
  // Liefert die unterstützten Werte einer Einstellung und setzt deren Anzahl.
  const uint8_t *getSettingCapabilities(uint8_t settingId, uint8_t &count) const;
  // Wandelt die aktuelle Auflösungs-ID in ein lesbares Kurzlabel um.
  const char *videoResolutionLabel() const override;
  // Wandelt die aktuelle Bildraten-ID in ein lesbares Kurzlabel um.
  const char *framesPerSecondLabel() const override;

  // Erstellt OSD-Zeile 1 in den bereitgestellten Puffer.
  void getCustomOsdMsg1(char *out, size_t outLen) const override;
  // Erstellt OSD-Zeile 2 in den bereitgestellten Puffer.
  void getCustomOsdMsg2(char *out, size_t outLen) const override;
  // Erstellt OSD-Zeile 3 in den bereitgestellten Puffer.
  void getCustomOsdMsg3(char *out, size_t outLen) const override;
  // Erstellt OSD-Zeile 4 in den bereitgestellten Puffer.
  void getCustomOsdMsg4(char *out, size_t outLen) const override;

  // Liefert den Namen des Kameramodells.
  const std::string &getModelName() const override { return modelName_; }
  // Liefert die installierte Firmwareversion.
  const std::string &getFirmwareVersion() const override { return firmwareVersion_; }
  // Liefert die Seriennummer der Kamera.
  const std::string &getSerialNumber() const override { return serialNumber_; }
  // Liefert die numerische Modellkennung.
  uint8_t getModelNumber() const { return modelNumber_; }

  // Liefert die Zahl der aktuell gespeicherten Presets.
  uint8_t getPresetCount() const { return presetCount_; }
  // Liefert Preset-Metadaten oder nullptr bei ungültigem Index.
  const PresetInfo *getPreset(uint8_t index) const;
  // Liefert die ID eines Presets oder 0 bei ungültigem Index.
  uint32_t getPresetId(uint8_t index) const;
  // Meldet, ob mindestens ein Preset gespeichert ist.
  bool hasPresets() const { return presetCount_ > 0; }
  // Löscht alle gespeicherten Presets und Gruppen.
  void clearPresets();

  // Erstellt ein Preset-Label im Aufruferpuffer und gibt es zurück.
  const char *getPresetTitleLabel(uint8_t index, char *buf, size_t bufLen) const;

  // Liefert die Zahl der bekannten Preset-Gruppen.
  uint8_t getPresetGroupCount() const { return presetGroupCount_; }
  // Liefert Gruppendaten oder nullptr bei ungültigem Index.
  const PresetGroupInfo *getPresetGroup(uint8_t index) const;
  // Liefert die ID des aktuell ausgewählten Presets.
  uint32_t getCurrentPresetId() const { return currentPresetId_; }

  // Liefert den BLE-Befehls-Waiter.
  BleWaiter &cmdWait() { return cmdWait_; }
  // Liefert den Einstellungs-Waiter.
  BleWaiter &settingWait() { return settingWait_; }
  // Liefert den Abfrage-Waiter.
  BleWaiter &queryWait() { return queryWait_; }
  // Liefert den BLE-Befehls-Waiter als konstante Referenz.
  const BleWaiter &cmdWait() const { return cmdWait_; }
  // Liefert den Einstellungs-Waiter als konstante Referenz.
  const BleWaiter &settingWait() const { return settingWait_; }
  // Liefert den Abfrage-Waiter als konstante Referenz.
  const BleWaiter &queryWait() const { return queryWait_; }

  // Meldet, ob eine Befehlsantwort eingetroffen ist.
  bool cmdResponseReceived() const { return cmdWait_.done(); }
  // Liefert die ID der letzten Befehlsantwort.
  uint8_t lastCmdId() const { return cmdWait_.id(); }
  // Liefert den Status der letzten Befehlsantwort.
  uint8_t lastCmdStatus() const { return cmdWait_.status(); }
  // Setzt das Abschlussflag der Befehlsantwort zurück.
  void clearCmdResponse() { cmdWait_.clearDone(); }

  // Meldet, ob eine Einstellungsantwort eingetroffen ist.
  bool settingResponseReceived() const { return settingWait_.done(); }
  // Liefert die ID der letzten Einstellungsantwort.
  uint8_t lastSettingId() const { return settingWait_.id(); }
  // Liefert den Status der letzten Einstellungsantwort.
  uint8_t lastSettingStatus() const { return settingWait_.status(); }
  // Setzt das Abschlussflag der Einstellungsantwort zurück.
  void clearSettingResponse() { settingWait_.clearDone(); }

  // Erstellt den BLE-Payload zum Ein- oder Ausschalten des Auslösers.
  size_t buildShutter(bool on, uint8_t *out) const;
  // Erstellt eine Abfrage der Kamera-Statuswerte.
  size_t buildQueryStatus(uint8_t *out) const;
  // Erstellt die Registrierung für Statusbenachrichtigungen.
  size_t buildRegisterStatusUpdates(uint8_t *out) const;
  // Erstellt eine Abfrage der unterstützten Kameraeinstellungen.
  size_t buildQuerySettings(uint8_t *out) const;
  // Erstellt die Registrierung für Einstellungsbenachrichtigungen.
  size_t buildRegisterSettingUpdates(uint8_t *out) const;
  // Erstellt eine Abfrage der Hardwareinformationen.
  size_t buildQueryHardwareInfo(uint8_t *out) const;
  // Erstellt eine Abfrage der verfügbaren Presets.
  size_t buildQueryAvailablePresets(uint8_t *out) const;
  // Erstellt eine Abfrage eines einzelnen Statuswerts.
  size_t buildQuerySingleStatus(uint8_t queryId, uint8_t *out) const;
  // Erstellt eine Abfrage eines einzelnen Einstellungswerts.
  size_t buildQuerySingleSetting(uint8_t queryId, uint8_t *out) const;
  // Erstellt eine Abfrage der unterstützten Werte einer Einstellung.
  size_t buildQuerySettingCapabilities(uint8_t settingId, uint8_t *out) const;
  // Erstellt den Payload zum Laden eines Presets anhand seiner ID.
  size_t buildLoadPreset(uint32_t presetId, uint8_t *out) const;
  // Erstellt den Payload zum Setzen eines einzelnen Einstellungswerts.
  size_t buildSetSetting(uint8_t settingId, uint8_t value, uint8_t *out) const;

  // Verarbeitet eine BLE-Abfrageantwort und aktualisiert den Kamera-Zustand.
  void onQueryResponse(uint8_t *data, size_t length);
  // Verarbeitet eine BLE-Befehlsantwort und aktualisiert den passenden Waiter.
  void onCommandResponse(uint8_t *data, size_t length);
  // Verarbeitet eine BLE-Einstellungsantwort und aktualisiert den Zustand.
  void onSettingResponse(uint8_t *data, size_t length);

private:
  // Dekodiert Werte aus einer Antwort auf GET_SETTING_VALUES.
  void onQuerySettingValuesResponse(uint8_t *data, size_t length);
  // Dekodiert Statuswerte aus einer Antwort auf GET_STATUS_VALUES.
  void onQueryStatusValuesResponse(uint8_t *data, size_t length);
  // Speichert unterstützte Werte aus einer Capability-Antwort.
  void onQuerySettingCapabilitiesResponse(uint8_t *data, size_t length);

  // Übernimmt die aktive Preset-ID aus einer dekodierten Statusnachricht.
  void applyPresetStatus(const ProtoBuff::PresetStatus &status);
  // Fügt ein Preset zur begrenzten internen Liste hinzu.
  void addPreset(const PresetInfo &preset);

  uint8_t batteryPercent_ = 0;
  uint8_t batteryBars_ = 0;
  bool encodingActive_ = false;
  bool systemBusy_ = false;
  bool legacyApi_ = false;
  uint32_t remainingVideoSeconds_ = 0;
  uint32_t encodingDurationSeconds_ = 0;
  uint32_t sdRemaining_ = 0;
  uint32_t sdCapacity_ = 0;
  uint8_t videoResolution_ = 0;
  uint8_t framesPerSecond_ = 0;
  uint8_t videoLens_ = 0;
  uint8_t hypersmooth_ = 0;

  struct SettingCapabilities
  {
    uint8_t values[MAX_SETTING_CAPABILITIES] = {};
    uint8_t settingId = 0;
    uint8_t count = 0;
    volatile bool valid = false;
  };
  SettingCapabilities capabilities_;

  uint8_t modelNumber_ = 0;
  std::string modelName_;
  std::string firmwareVersion_;
  std::string serialNumber_;

  PresetGroupInfo presetGroupList_[MAX_PRESET_GROUPS];
  uint8_t presetGroupCount_ = 0;

  PresetInfo presetList_[MAX_PRESETS];
  uint8_t presetCount_ = 0;
  uint32_t currentPresetId_ = 0;

  BleWaiter cmdWait_;
  BleWaiter settingWait_;
  BleWaiter queryWait_;
};
