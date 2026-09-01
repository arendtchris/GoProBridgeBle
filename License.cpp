#include "License.h"
#include "mbedtls/sha256.h"
#include <cstring>

// Factory-Whitelist (eFuse-MAC)
static const uint64_t kLicensedDevices[] = {
  0x7850D0AD4F7C,
  0xB414FE3F1FB8
};

License::License(AppSettings& settings) : settings_(settings) {}

void License::setSalt(const char* salt) {
  if (salt && salt[0]) salt_ = salt;
}

uint64_t License::chipId() const {
  return ESP.getEfuseMac();
}

String License::deviceId() const {
  char buf[64];
  snprintf(buf, sizeof(buf), "CAMBRIDGE-ESP32-%012llX", (unsigned long long)chipId());
  return String(buf);
}

String License::sha256Hex(const String& input) {
  uint8_t hash[32];
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts(&ctx, 0);
  mbedtls_sha256_update(&ctx, (const unsigned char*)input.c_str(), input.length());
  mbedtls_sha256_finish(&ctx, hash);
  mbedtls_sha256_free(&ctx);

  String result;
  result.reserve(64);
  for (int i = 0; i < 32; i++) {
    if (hash[i] < 16) result += '0';
    result += String(hash[i], HEX);
  }
  result.toUpperCase();
  return result;
}

String License::expectedHash() const {
  return sha256Hex(deviceId() + String(salt_));
}

bool License::isFactoryLicensed() const {
  const uint64_t id = chipId();
  for (size_t i = 0; i < sizeof(kLicensedDevices) / sizeof(kLicensedDevices[0]); i++) {
    if (id == kLicensedDevices[i]) return true;
  }
  return false;
}

bool License::isStoredLicensed() const {
  String stored = settings_.getLicenseHash();
  if (stored.length() == 0) return false;
  return stored.equalsIgnoreCase(expectedHash());
}

bool License::check() {
  active_ = isFactoryLicensed() || isStoredLicensed();
  if (!active_) {
    Serial.printf("Serial: 0x%012llX  Device: %s\n", (unsigned long long)chipId(), deviceId().c_str());
    Serial.println(F("Not licensed – send: LICENSE:<hash>"));
  }
  return active_;
}

bool License::activate(const String& serverHash) {
  const String localHash = expectedHash();

  Serial.println();
  Serial.println(F("License activation"));
  Serial.println(F("------------------"));
  Serial.print(F("Device ID  : "));
  Serial.println(deviceId());
  Serial.print(F("Server Hash: "));
  Serial.println(serverHash);
  Serial.print(F("Local Hash : "));
  Serial.println(localHash);

  if (!serverHash.equalsIgnoreCase(localHash)) {
    Serial.println(F("LICENSE INVALID"));
    active_ = false;
    return false;
  }

  settings_.setLicenseHash(localHash);
  active_ = true;
  Serial.println(F("LICENSE ACTIVE (saved)"));
  return true;
}

void License::clear() {
  settings_.clearLicenseHash();
  // Factory-Geräte bleiben lizenziert
  active_ = isFactoryLicensed();
  Serial.println(active_
    ? F("License hash cleared (factory whitelist still active)")
    : F("License cleared"));
}

void License::printStatus() const {
  Serial.print(F("Device ID: "));
  Serial.println(deviceId());
  Serial.printf("Chip MAC : 0x%012llX\n", (unsigned long long)chipId());
  Serial.printf("Licensed : %s\n", active_ ? "yes" : "no");
}
