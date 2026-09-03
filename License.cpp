#include "License.h"
#include "mbedtls/sha256.h"
#include <cstring>
#include "esp_mac.h"

// Factory-Whitelist (eFuse-MAC)
static const uint64_t kLicensedDevices[] = {};

License::License(AppSettings& settings) : settings_(settings) {}

void License::setSalt(const char* salt) {
  if (salt && salt[0]) salt_ = salt;
}

String License::deviceId() const {
  uint8_t mac[6] = {0};

  esp_read_mac(mac, ESP_MAC_WIFI_STA);

  char buf[40];
  snprintf(buf, sizeof(buf),
           "CAMBRIDGE-ESP32-0x%02X%02X%02X%02X%02X%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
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

 

bool License::isStoredLicensed() const {
  String stored = settings_.getLicenseHash();
  if (stored.length() == 0) return false;
  return stored.equalsIgnoreCase(expectedHash());
}

bool License::check() {
  active_ = isStoredLicensed();
  if (!active_) {
    Serial.printf("Device: %s\n", deviceId().c_str());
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
 
  Serial.println("License hash cleared");
}

void License::printStatus() const {
  Serial.print(F("Device ID: "));
  Serial.println(deviceId());
  Serial.printf("Licensed : %s\n", active_ ? "yes" : "no");
}
