#pragma once

// Blackmagic Camera Control BLE UUIDs.
// Keep these separate from the GoPro UUID definitions in GoProProtocol.h.
namespace BlackmagicProtocol
{
namespace Ble
{
static constexpr const char *DEVICE_INFORMATION_SERVICE = "180A";
static constexpr const char *MANUFACTURER               = "2A29";
static constexpr const char *MODEL                       = "2A24";

static constexpr const char *CAMERA_SERVICE = "291D567A-6D75-11E6-8B77-86F30CA893D3";
static constexpr const char *OUTGOING_CAMERA_CONTROL = "5DD3465F-1AEE-4299-8493-D2ECA2F8E1BB";
static constexpr const char *INCOMING_CAMERA_CONTROL = "B864E140-76A0-416A-BF30-5876504537D9";
static constexpr const char *TIMECODE = "6D8E2110-86F1-41BF-9AEF-451D87E976C8";
static constexpr const char *CAMERA_STATUS = "7FE8691D-95DC-4FC5-8ABD-CA74339B51B9";
static constexpr const char *DEVICE_NAME = "FFAC0C52-C9FB-41A0-B063-CC76282EB89C";
static constexpr const char *PROTOCOL_VERSION = "8F1FD018-B508-456F-8F82-3D392BEE2706";
} // namespace Ble

namespace CameraStatus
{
static constexpr uint8_t POWER_ON               = 0x01;
static constexpr uint8_t CONNECTED              = 0x02;
static constexpr uint8_t PAIRED                 = 0x04;
static constexpr uint8_t VERSIONS_VERIFIED      = 0x08;
static constexpr uint8_t INITIAL_PAYLOAD_RECEIVED = 0x10;
static constexpr uint8_t CAMERA_READY           = 0x20;
} // namespace CameraStatus

static constexpr uint8_t CONTROL_HEADER_SIZE = 8;
static constexpr uint8_t CONTROL_MAX_DATA_SIZE = 8;
static constexpr uint8_t CONTROL_MAX_PACKET_SIZE = CONTROL_HEADER_SIZE + CONTROL_MAX_DATA_SIZE;
} // namespace BlackmagicProtocol
