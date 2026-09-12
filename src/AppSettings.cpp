#include "AppSettings.h"

bool AppSettings::begin() {
  if (!prefs_.begin(NS, true)) {
    // Namespace anlegen
    if (!prefs_.begin(NS, false)) return false;
    prefs_.end();
    if (!prefs_.begin(NS, true)) return false;
  }
  rcShutterChannel_ = prefs_.getUChar(KEY_RC_CH, MSP_RC_SHUTTER_CH);
  prefs_.end();
  if (rcShutterChannel_ > 15) rcShutterChannel_ = MSP_RC_SHUTTER_CH;
  ready_ = true;
  return true;
}

bool AppSettings::openRead() {
  return prefs_.begin(NS, true);
}

bool AppSettings::openWrite() {
  return prefs_.begin(NS, false);
}

void AppSettings::close() {
  prefs_.end();
}

void AppSettings::setRcShutterChannel(uint8_t ch) {
  if (ch > 15) ch = MSP_RC_SHUTTER_CH;
  rcShutterChannel_ = ch;
  if (openWrite()) {
    prefs_.putUChar(KEY_RC_CH, ch);
    close();
  }
}

String AppSettings::getLicenseHash() const {
  Preferences p;
  if (!p.begin(NS, true)) return String();
  String s = p.getString(KEY_LIC, "");
  p.end();
  return s;
}

void AppSettings::setLicenseHash(const String& hash) {
  if (openWrite()) {
    prefs_.putString(KEY_LIC, hash);
    close();
  }
}

void AppSettings::clearLicenseHash() {
  if (openWrite()) {
    prefs_.remove(KEY_LIC);
    close();
  }
}
