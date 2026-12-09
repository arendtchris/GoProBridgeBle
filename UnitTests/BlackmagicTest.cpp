#include "../src/Blackmagic.h"
#include "../src/Camera.h"

#include <assert.h>
#include <string.h>
#include <type_traits>

// The legacy GoPro Camera must remain a concrete implementation of ICamera.
static_assert(!std::is_abstract<Camera>::value, "Camera must implement ICamera");

int main()
{
  Blackmagic blackmagic;
  ICamera &camera = blackmagic;

  assert(camera.getCameraType() == ICamera::Type::Blackmagic);
  assert(!camera.isRecording());
  assert(!blackmagic.isRecordingKnown());

  const uint8_t timecode[] = {0x09, 0x12, 0x53, 0x10};
  assert(blackmagic.onTimecodeNotification(timecode, sizeof(timecode)));
  assert(blackmagic.getTimecode() == "09:12:53:10");

  char line[32] = {};
  camera.getCustomOsdMsg2(line, sizeof(line));
  assert(strcmp(line, "09:12:53:10") == 0);

  blackmagic.onCameraStatusNotification(BlackmagicProtocol::CameraStatus::CAMERA_READY |
                                        BlackmagicProtocol::CameraStatus::PAIRED);
  assert(blackmagic.isCameraReady());
  assert(blackmagic.isPaired());
  camera.getCustomOsdMsg4(line, sizeof(line));
  assert(strcmp(line, "BM READY") == 0);

  blackmagic.setRecordingState(true);
  assert(camera.isRecording());
  camera.getCustomOsdMsg1(line, sizeof(line));
  assert(strcmp(line, "REC") == 0);

  const uint8_t exposure[] = {0x10, 0x27, 0x00, 0x00};
  uint8_t packet[BlackmagicProtocol::CONTROL_MAX_PACKET_SIZE] = {};
  const size_t packetLength = blackmagic.buildControlMessage(
      4, 1, 5, 3, 0, exposure, sizeof(exposure), packet, sizeof(packet));
  assert(packetLength == 12);
  assert(packet[0] == 4 && packet[1] == 8);
  assert(packet[4] == 1 && packet[5] == 5 && packet[6] == 3);
  assert(packet[8] == 0x10 && packet[9] == 0x27);

  // Invalid BCD must be rejected and clear the cached timecode.
  const uint8_t invalidTimecode[] = {0x0A, 0x12, 0x53, 0x10};
  assert(!blackmagic.onTimecodeNotification(invalidTimecode, sizeof(invalidTimecode)));
  assert(!blackmagic.hasTimecode());

  return 0;
}
