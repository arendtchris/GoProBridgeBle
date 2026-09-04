#include "Camera.h"

size_t Camera::buildRegisterSettingUpdates(uint8_t* out, size_t maxLen) const {
  static const uint8_t k[] = { 0x03, 0x52, 0x02, 0x03 };
  if (!out || maxLen < sizeof(k)) return 0;
  memcpy(out, k, sizeof(k));
  return sizeof(k);
}
