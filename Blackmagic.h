#pragma once

#include "ICamera.h"
#include "BlackmagicProtocol.h"

#include <stdint.h>
#include <stddef.h>
#include <string>

// Protocol/state implementation for a Blackmagic camera.
// BLE discovery, pairing and GATT I/O are deliberately owned by a transport
// class; this class only models camera state and builds/parses protocol data.
class Blackmagic : public ICamera
{
public:
  explicit Blackmagic(const char *modelName = "Pocket Cinema Camera 4K");

  Type getCameraType() const override { return Type::Blackmagic; }
  bool isRecording() const override { return recordingKnown_ && recording_; }
  bool isRecordingKnown() const { return recordingKnown_; }
  bool isSystemBusy() const override { return false; }

  uint8_t getBatteryPercent() const override { return 0; }
  uint8_t getBatteryBars() const override { return 0; }
  uint32_t getRemainingVideoSeconds() const override { return 0; }
  uint32_t getEncodingDurationSeconds() const override { return 0; }
  uint32_t getSdRemaining() const override { return 0; }
  uint32_t getSdCapacity() const override { return 0; }

  uint8_t getVideoResolution() const override { return videoResolution_; }
  uint8_t getFramesPerSecond() const override { return framesPerSecond_; }
  const char *videoResolutionLabel() const override;
  const char *framesPerSecondLabel() const override;

  const std::string &getModelName() const override { return modelName_; }
  const std::string &getFirmwareVersion() const override { return firmwareVersion_; }
  const std::string &getSerialNumber() const override { return serialNumber_; }

  void getCustomOsdMsg1(char *out, size_t outLen) const override;
  void getCustomOsdMsg2(char *out, size_t outLen) const override;
  void getCustomOsdMsg3(char *out, size_t outLen) const override;
  void getCustomOsdMsg4(char *out, size_t outLen) const override;

  // Called by the BLE transport when the corresponding notifications arrive.
  void onCameraStatusNotification(uint8_t status);
  bool onTimecodeNotification(const uint8_t *data, size_t length);
  void setRecordingState(bool recording, bool known = true);
  void setVideoMode(uint8_t resolution, uint8_t framesPerSecond);
  void setDeviceInfo(const std::string &model, const std::string &firmware,
                     const std::string &serial);

  uint8_t getCameraStatus() const { return cameraStatus_; }
  bool isCameraReady() const;
  bool isPaired() const;
  bool hasTimecode() const { return timecodeValid_; }
  const std::string &getTimecode() const { return timecode_; }

  // Builds one Camera Control message. dataLength is limited to eight bytes.
  // The caller chooses the destination/category/parameter according to the
  // official Camera Control protocol and sends the result to the BLE TX UUID.
  size_t buildControlMessage(uint8_t destination, uint8_t category,
                             uint8_t parameter, uint8_t dataType,
                             uint8_t operation, const uint8_t *data,
                             uint8_t dataLength, uint8_t *out,
                             size_t outCapacity) const;

private:
  static void copyText(char *out, size_t outLen, const char *text);

  std::string modelName_;
  std::string firmwareVersion_;
  std::string serialNumber_;
  std::string timecode_;

  uint8_t cameraStatus_ = 0;
  uint8_t videoResolution_ = 0;
  uint8_t framesPerSecond_ = 0;
  bool recording_ = false;
  bool recordingKnown_ = false;
  bool timecodeValid_ = false;
};
