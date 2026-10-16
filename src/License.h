#pragma once

#include <Arduino.h>
#include "AppSettings.h"

/**
 * License – Factory-Whitelist (eFuse-MAC) + SHA256-Aktivierung
 *
 * Hash = SHA256( DeviceID + Salt )
 * DeviceID z.B. CB-ESP32-C3(REVISION4)-7850D0AD4F7C
 * Aktivierung: LICENSE:<64-hex>  (Serial / Web)
 * Persistenz über AppSettings (lic_hash)
 */
class License {
public:
  // Bindet die Lizenzprüfung an die persistente Einstellungsablage.
  explicit License(AppSettings& settings);

  /** Salt ändern (Default im .cpp). */
  void setSalt(const char* salt);

  /** Aktueller Status (nach check() / activate()). */
  bool isActive() const { return active_; }

  /**
   * Factory-Whitelist oder gespeicherter Hash.
   * @return true wenn lizenziert
   */
  bool check();

  /**
   * Server-Hash prüfen und bei Erfolg in NVS speichern.
   * @param serverHash  64 Hex-Zeichen (case-insensitive)
   */
  bool activate(const String& serverHash);

  /** Gespeicherten Hash löschen; Factory-Whitelist bleibt gültig. */
  void clear();

  // Erzeugt die Gerätekennung aus der WLAN-MAC-Adresse.
  String deviceId() const;
  // Berechnet den erwarteten Aktivierungshash aus Gerätekennung und Salt.
  String expectedHash() const;

  // Gibt Gerätekennung und aktuellen Aktivierungsstatus über Serial aus.
  void printStatus() const;

private:
  AppSettings& settings_;
  const char* salt_ = "E1CB281809F6DA7FFE806FF164D7B1F2";
  bool active_ = false;

  // Wandelt den SHA-256-Hash des Eingabetextes in 64 Hex-Zeichen um.
  static String sha256Hex(const String& input);
  // Vergleicht den gespeicherten Hash mit dem für dieses Gerät erwarteten Hash.
  bool isStoredLicensed() const;
};
