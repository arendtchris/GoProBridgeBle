#include "Blackmagic.h"

#include <stdio.h>

Blackmagic::Blackmagic(const char *modelName)
    : modelName_(modelName ? modelName : "Blackmagic Camera")
{
}

const char *Blackmagic::videoResolutionLabel() const
{
  return videoResolution_ ? "configured" : "N/A";
}

const char *Blackmagic::framesPerSecondLabel() const
{
  return framesPerSecond_ ? "configured" : "N/A";
}

void Blackmagic::copyText(char *out, size_t outLen, const char *text)
{
  if (!out || outLen == 0)
    return;
  snprintf(out, outLen, "%s", text ? text : "");
}

void Blackmagic::getCustomOsdMsg1(char *out, size_t outLen) const
{
  if (!recordingKnown_)
    copyText(out, outLen, "BM CAMERA");
  else
    copyText(out, outLen, recording_ ? "REC" : "STBY");
}

void Blackmagic::getCustomOsdMsg2(char *out, size_t outLen) const
{
  copyText(out, outLen, timecodeValid_ ? timecode_.c_str() : "TC --:--:--:--");
}

void Blackmagic::getCustomOsdMsg3(char *out, size_t outLen) const
{
  copyText(out, outLen, modelName_.c_str());
}

void Blackmagic::getCustomOsdMsg4(char *out, size_t outLen) const
{
  if (isCameraReady())
    copyText(out, outLen, "BM READY");
  else if (isPaired())
    copyText(out, outLen, "BM PAIRED");
  else if (cameraStatus_ & BlackmagicProtocol::CameraStatus::CONNECTED)
    copyText(out, outLen, "BM CONNECT");
  else
    copyText(out, outLen, "BM OFFLINE");
}

void Blackmagic::onCameraStatusNotification(uint8_t status)
{
  cameraStatus_ = status;
}

bool Blackmagic::onTimecodeNotification(const uint8_t *data, size_t length)
{
  if (!data || length < 4)
  {
    timecodeValid_ = false;
    timecode_.clear();
    return false;
  }

  // The characteristic encodes HH:MM:SS:FF as four packed-BCD bytes.
  for (uint8_t i = 0; i < 4; ++i)
  {
    if ((data[i] >> 4) > 9 || (data[i] & 0x0F) > 9)
    {
      timecodeValid_ = false;
      timecode_.clear();
      return false;
    }
  }

  char formatted[12];
  snprintf(formatted, sizeof(formatted), "%02u:%02u:%02u:%02u",
           static_cast<unsigned>(((data[0] >> 4) * 10) + (data[0] & 0x0F)),
           static_cast<unsigned>(((data[1] >> 4) * 10) + (data[1] & 0x0F)),
           static_cast<unsigned>(((data[2] >> 4) * 10) + (data[2] & 0x0F)),
           static_cast<unsigned>(((data[3] >> 4) * 10) + (data[3] & 0x0F)));
  timecode_ = formatted;
  timecodeValid_ = true;
  return true;
}

void Blackmagic::setRecordingState(bool recording, bool known)
{
  recording_ = recording;
  recordingKnown_ = known;
}

void Blackmagic::setVideoMode(uint8_t resolution, uint8_t framesPerSecond)
{
  videoResolution_ = resolution;
  framesPerSecond_ = framesPerSecond;
}

void Blackmagic::setDeviceInfo(const std::string &model,
                               const std::string &firmware,
                               const std::string &serial)
{
  if (!model.empty())
    modelName_ = model;
  firmwareVersion_ = firmware;
  serialNumber_ = serial;
}

bool Blackmagic::isCameraReady() const
{
  return (cameraStatus_ & BlackmagicProtocol::CameraStatus::CAMERA_READY) != 0;
}

bool Blackmagic::isPaired() const
{
  return (cameraStatus_ & BlackmagicProtocol::CameraStatus::PAIRED) != 0;
}

size_t Blackmagic::buildControlMessage(uint8_t destination, uint8_t category,
                                       uint8_t parameter, uint8_t dataType,
                                       uint8_t operation, const uint8_t *data,
                                       uint8_t dataLength, uint8_t *out,
                                       size_t outCapacity) const
{
  if (!out || dataLength > BlackmagicProtocol::CONTROL_MAX_DATA_SIZE ||
      (dataLength && !data) ||
      outCapacity < BlackmagicProtocol::CONTROL_HEADER_SIZE + dataLength)
    return 0;

  // Byte 1 counts bytes following the first four-byte transport header.
  out[0] = destination;
  out[1] = static_cast<uint8_t>(4 + dataLength);
  out[2] = 0; // command
  out[3] = 0; // reserved
  out[4] = category;
  out[5] = parameter;
  out[6] = dataType;
  out[7] = operation;

  for (uint8_t i = 0; i < dataLength; ++i)
    out[BlackmagicProtocol::CONTROL_HEADER_SIZE + i] = data[i];

  return BlackmagicProtocol::CONTROL_HEADER_SIZE + dataLength;
}
