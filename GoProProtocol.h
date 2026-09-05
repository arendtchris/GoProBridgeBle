#pragma once

#include <stdint.h>

namespace GoProProtocol {

// -----------------------------------------------------------------------------
// BLE service / characteristics
// -----------------------------------------------------------------------------
namespace Ble {

static constexpr const char* SERVICE      = "FEA6";
static constexpr const char* CMD_REQ      = "b5f90072-aa8d-11e3-9046-0002a5d5c51b";
static constexpr const char* CMD_RSP      = "b5f90073-aa8d-11e3-9046-0002a5d5c51b";
static constexpr const char* SETTINGS     = "b5f90074-aa8d-11e3-9046-0002a5d5c51b";
static constexpr const char* SETTINGS_RSP = "b5f90075-aa8d-11e3-9046-0002a5d5c51b";
static constexpr const char* QUERY_REQ    = "b5f90076-aa8d-11e3-9046-0002a5d5c51b";
static constexpr const char* QUERY_RSP    = "b5f90077-aa8d-11e3-9046-0002a5d5c51b";

} // namespace Ble

// -----------------------------------------------------------------------------
// Query / command IDs
// -----------------------------------------------------------------------------
namespace Command {

static constexpr uint8_t GET_SETTING_VALUES       = 0x12;
static constexpr uint8_t GET_STATUS_VALUES        = 0x13;
static constexpr uint8_t GET_SETTING_CAPABILITIES = 0x32;

static constexpr uint8_t REGISTER_SETTING_UPDATES = 0x52;
static constexpr uint8_t REGISTER_STATUS_UPDATES  = 0x53;

static constexpr uint8_t SETTING_VALUE_UPDATE = 0x92;
static constexpr uint8_t STATUS_VALUE_UPDATE  = 0x93;

static constexpr uint8_t SETTING = 0x22;
static constexpr uint8_t HARDWARE_INFO = 0x3C;
static constexpr uint8_t SHUTTER = 0x01;

} // namespace Command

// -----------------------------------------------------------------------------
// Known GoPro setting IDs
// -----------------------------------------------------------------------------
namespace Setting {

static constexpr uint8_t RESOLUTION = 0x02;
static constexpr uint8_t FPS        = 0x03;

} // namespace Setting

// -----------------------------------------------------------------------------
// Known GoPro status IDs used by Camera
// -----------------------------------------------------------------------------
namespace Status {

static constexpr uint8_t BATTERY_PERCENT       = 0x46;
static constexpr uint8_t ENCODING_ACTIVE       = 0x0A;
static constexpr uint8_t ENCODING_DURATION      = 0x0D;
static constexpr uint8_t SD_REMAINING           = 0x36;
static constexpr uint8_t SD_CAPACITY            = 0x75;
static constexpr uint8_t REMAINING_VIDEO_TIME_1 = 0x22;
static constexpr uint8_t REMAINING_VIDEO_TIME_2 = 0x23;
static constexpr uint8_t BATTERY_BARS           = 0x02;
static constexpr uint8_t SYSTEM_BUSY            = 0x08;

} // namespace Status

// -----------------------------------------------------------------------------
// Generic protocol values
// -----------------------------------------------------------------------------
namespace Value {

static constexpr uint8_t SUCCESS = 0x00;
static constexpr uint8_t SHUTTER_OFF = 0x00;
static constexpr uint8_t SHUTTER_ON  = 0x01;

} // namespace Value

} // namespace GoProProtocol
