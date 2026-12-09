#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string>

// Protocol-independent camera state exposed to the bridge/application layer.
// Transport and protocol-specific operations remain in the concrete camera drivers.
class ICamera
{
public:
  enum class Type : uint8_t
  {
    GoPro,
    Blackmagic
  };

  virtual ~ICamera() = default;

  virtual Type getCameraType() const = 0;
  virtual bool isRecording() const = 0;
  virtual bool isSystemBusy() const = 0;

  // Values that are not provided by a camera must be reported as zero.
  virtual uint8_t getBatteryPercent() const = 0;
  virtual uint8_t getBatteryBars() const = 0;
  virtual uint32_t getRemainingVideoSeconds() const = 0;
  virtual uint32_t getEncodingDurationSeconds() const = 0;
  virtual uint32_t getSdRemaining() const = 0;
  virtual uint32_t getSdCapacity() const = 0;

  // Common video information. Zero means unknown / not available.
  virtual uint8_t getVideoResolution() const = 0;
  virtual uint8_t getFramesPerSecond() const = 0;
  virtual const char *videoResolutionLabel() const = 0;
  virtual const char *framesPerSecondLabel() const = 0;

  virtual const std::string &getModelName() const = 0;
  virtual const std::string &getFirmwareVersion() const = 0;
  virtual const std::string &getSerialNumber() const = 0;

  virtual void getCustomOsdMsg1(char *out, size_t outLen) const = 0;
  virtual void getCustomOsdMsg2(char *out, size_t outLen) const = 0;
  virtual void getCustomOsdMsg3(char *out, size_t outLen) const = 0;
  virtual void getCustomOsdMsg4(char *out, size_t outLen) const = 0;
};
