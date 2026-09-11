#pragma once

#include <SerialDebug.h>
#include "ProtoBuff.h"
#include <stdint.h>
#include <string.h>
#include <string>

class Camera {
public:
  static constexpr uint8_t MAX_PRESETS = 32;

  struct PresetInfo {
    int32_t id = 0;
    int32_t groupId = 0;
    int32_t mode = 0;
    int32_t titleId = -1;
    int32_t titleNumber = 0;
    int32_t icon = 0;
    bool userDefined = false;
    bool modified = false;
    bool fixed = false;
    bool visible = true;
    std::string customName;
  };

  Camera() = default;

  void setDebug(bool on) { debugEnabled_ = on; }
  bool isDebug() const { return debugEnabled_; }

  uint8_t  getBatteryPercent() const          { return batteryPercent_; }
  uint8_t  getBatteryBars() const             { return batteryBars_; }
  bool     isEncoding() const                 { return encodingActive_; }
  bool     isSystemBusy() const               { return systemBusy_; }
  uint32_t getRemainingVideoSeconds() const   { return remainingVideoSeconds_; }
  uint32_t getEncodingDurationSeconds() const { return encodingDurationSeconds_; }
  uint32_t getSdRemaining() const             { return sdRemaining_; }
  uint32_t getSdCapacity() const              { return sdCapacity_; }
  uint8_t  getVideoResolution() const         { return videoResolution_; }
  uint8_t  getFramesPerSecond() const         { return framesPerSecond_; }
  const char* videoResolutionLabel() const;
  const char* framesPerSecondLabel() const;

  void getCustomOsdMsg1(char* out, size_t outLen) const;
  void getCustomOsdMsg2(char* out, size_t outLen) const;
  void getCustomOsdMsg3(char* out, size_t outLen) const;
  void getCustomOsdMsg4(char* out, size_t outLen) const;

  const std::string& getModelName() const       { return modelName_; }
  const std::string& getFirmwareVersion() const { return firmwareVersion_; }
  const std::string& getSerialNumber() const    { return serialNumber_; }
  uint8_t            getModelNumber() const     { return modelNumber_; }

  uint8_t getPresetCount() const { return presetCount_; }
  const PresetInfo* getPreset(uint8_t index) const;
  bool hasPresets() const { return presetCount_ > 0; }
  void clearPresets();

  bool     cmdResponseReceived() const     { return cmdResponseReceived_; }
  uint8_t  lastCmdId() const               { return lastCmdId_; }
  uint8_t  lastCmdStatus() const           { return lastCmdStatus_; }
  void     clearCmdResponse()              { cmdResponseReceived_ = false; }

  bool     settingResponseReceived() const { return settingResponseReceived_; }
  uint8_t  lastSettingId() const           { return lastSettingId_; }
  uint8_t  lastSettingStatus() const       { return lastSettingStatus_; }
  void     clearSettingResponse()          { settingResponseReceived_ = false; }

  size_t buildShutter(bool on, uint8_t* out, size_t maxLen) const;
  size_t buildQueryStatus(uint8_t* out, size_t maxLen) const;
  size_t buildRegisterStatusUpdates(uint8_t* out, size_t maxLen) const;
  size_t buildQuerySettings(uint8_t* out, size_t maxLen) const;
  size_t buildRegisterSettingUpdates(uint8_t* out, size_t maxLen) const;
  size_t buildQueryHardwareInfo(uint8_t* out, size_t maxLen) const;
  size_t buildQueryAvailablePresets(uint8_t* out, size_t maxLen) const;
  size_t buildQuerySingleStatus(uint8_t queryId, uint8_t* out, size_t maxLen) const;
  size_t buildQuerySingleSetting(uint8_t queryId, uint8_t* out, size_t maxLen) const;
  size_t buildSetSetting(uint8_t settingId, const uint8_t* value, uint8_t valueLen,
                         uint8_t* out, size_t maxLen) const;

  void onQueryResponse(uint8_t* data, size_t length);
  void onCommandResponse(uint8_t* data, size_t length);
  void onSettingResponse(uint8_t* data, size_t length);

private:
  void onQuerySettingValuesResponse(uint8_t* data, size_t length);
  void onQueryStatusValuesResponse(uint8_t* data, size_t length);
  void onQuerySettingCapabilitiesResponse(uint8_t* data, size_t length);
  void onGetAvailablePresetsResponse(const uint8_t* data, size_t length);

  bool parsePresetGroup(const uint8_t* data, size_t length, int32_t groupId);
  bool parsePreset(const uint8_t* data, size_t length, int32_t groupId);
  void addPreset(const PresetInfo& preset);

  bool debugEnabled_ = false;

  uint8_t  batteryPercent_ = 0;
  uint8_t  batteryBars_ = 0;
  bool     encodingActive_ = false;
  bool     systemBusy_ = false;
  uint32_t remainingVideoSeconds_ = 0;
  uint32_t encodingDurationSeconds_ = 0;
  uint32_t sdRemaining_ = 0;
  uint32_t sdCapacity_ = 0;
  uint8_t  videoResolution_ = 0;
  uint8_t  framesPerSecond_ = 0;

  uint8_t     modelNumber_ = 0;
  std::string modelName_;
  std::string firmwareVersion_;
  std::string serialNumber_;

  PresetInfo presetList_[MAX_PRESETS];
  uint8_t presetCount_ = 0;

  volatile bool    cmdResponseReceived_ = false;
  volatile uint8_t lastCmdId_ = 0;
  volatile uint8_t lastCmdStatus_ = 0xFF;

  volatile bool    settingResponseReceived_ = false;
  volatile uint8_t lastSettingId_ = 0;
  volatile uint8_t lastSettingStatus_ = 0xFF;
};
