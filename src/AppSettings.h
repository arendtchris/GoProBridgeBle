#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include <nvs.h>
#include <nvs_flash.h>
 

/**
 * AppSettings – abgesicherte / persistente Werte in NVS (Preferences)
 *
 * Namespace: "goprobridge"
 * Keys: rc_ch, lic_hash, um0..um3, up1..up3, fc_link, …
 */
class AppSettings {
public:
  // Erstellt den Preferences-Zugriff; geöffnet wird NVS erst mit begin().
  AppSettings() = default;

  /** NVS öffnen (einmal in setup). */
  bool begin();

  // ---- USER mode range overrides ----
  // Lädt den gespeicherten AUX-Bereich und liefert false bei fehlenden/ungültigen Daten.
  bool getUserModeOverride(uint8_t userIndex, uint8_t& auxChannel, uint8_t& startStep, uint8_t& endStep) const;
  // Speichert einen gültigen AUX-Kanal samt Start- und Endschritt.
  void setUserModeOverride(uint8_t userIndex, uint8_t auxChannel, uint8_t startStep, uint8_t endStep);
  // Entfernt den gespeicherten AUX-Bereich für den USER-Modus.
  void clearUserModeOverride(uint8_t userIndex);

  // ---- USER2..USER4 → GoPro preset slot ----
  static constexpr uint8_t PRESET_SLOT_DISABLED = 0xFF;
  // Liefert den gespeicherten Slot oder den Standardwert für den USER-Modus.
  uint8_t getUserPresetSlot(uint8_t userIndex) const;
  // Speichert die Zuordnung eines USER-Modus zu einem Preset-Slot.
  void setUserPresetSlot(uint8_t userIndex, uint8_t presetIndex);
  // Entfernt die gespeicherte Preset-Zuordnung.
  void clearUserPresetSlot(uint8_t userIndex);

  // ---- FC link mode (0=Betaflight, 1=KISS passthrough) ----
  // Liefert den gespeicherten, auf bekannte Betriebsarten begrenzten FC-Modus.
  uint8_t getFcLinkMode() const;
  // Speichert den FC-Modus, sofern er Betaflight oder KISS entspricht.
  void setFcLinkMode(uint8_t mode);
  // Prüft, ob der gespeicherte FC-Modus den KISS-Passthrough aktiviert.
  bool isKissPassthrough() const { return getFcLinkMode() == FC_LINK_KISS_PASSTHROUGH; }

  // ---- Lizenz-Hash (SHA256 hex) ----
  // Liest den Lizenz-Hash aus dem NVS oder liefert einen leeren String.
  String getLicenseHash() const;
  // Speichert den Lizenz-Hash im NVS.
  void setLicenseHash(const String& hash);
  // Löscht den gespeicherten Lizenz-Hash.
  void clearLicenseHash();

/** Alle Keys im NVS-Namespace "goprobridge" loggen (ohne Instanz). */
static void printAll();

private:
  static constexpr const char* NS = "goprobridge";
  static constexpr const char* KEY_RC_CH = "rc_ch";
  static constexpr const char* KEY_LIC   = "lic_hash";
  static constexpr const char* KEY_FC_LINK = "fc_link";

  Preferences prefs_;
  bool ready_ = false;
  // Öffnet den Namespace für lesenden Zugriff.
  bool openRead();
  // Öffnet den Namespace für schreibenden Zugriff.
  bool openWrite();
  // Schließt den zuvor geöffneten Preferences-Namespace.
  void close();
};
