#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/**
 * Lightweight GoPro NotifyPresetStatus decoder (no nanopb).
 *
 * Wire: F5 F2 + NotifyPresetStatus.
 * Stores only what Load / USER / OSD need: id, group, mode, titleId.
 * setting_array is skipped on the wire (not stored) to save RAM/stack.
 */
class ProtoBuff
{
public:
  static constexpr uint8_t MAX_PRESET_GROUPS = 4;
  static constexpr uint8_t MAX_PRESETS_PER_GROUP = 16;
  static constexpr uint8_t MAX_FLAT_PRESETS = 32;
  static constexpr size_t MAX_NAME_LEN = 16; // Open GoPro custom name limit + NUL

  struct Preset
  {
    int32_t id = 0;
    int32_t mode = 0;
    int32_t titleId = -1;
    int32_t titleNumber = 0;
    bool userDefined = false;
    char customName[MAX_NAME_LEN + 1] = {};
  };

  struct PresetGroup
  {
    int32_t id = 0;
    uint8_t presetCount = 0;
    Preset presets[MAX_PRESETS_PER_GROUP];
  };

  /**
   * Prefer filling this flat list in Camera (member/static), not a large
   * PresetStatus on the BLE-task stack.
   */
  struct FlatPreset
  {
    int32_t id = 0;
    int32_t groupId = 0;
    int32_t mode = 0;
    int32_t titleId = -1;
    int32_t titleNumber = 0;
    bool userDefined = false;
    char customName[MAX_NAME_LEN + 1] = {};
  };

  struct PresetStatus
  {
    uint8_t groupCount = 0;
    PresetGroup groups[MAX_PRESET_GROUPS];

    // Setzt Gruppenzahl und gespeicherte Gruppendaten zurück.
    void clear();

    /** Wandelt Gruppen in eine flache Liste um und liefert die Zahl der Einträge. */
    uint8_t flatten(FlatPreset* out, uint8_t outMax) const;
  };

  enum class Action : uint8_t
  {
    None = 0,
    GetAvailablePresets,
  };

  struct Message
  {
    uint8_t featureId;
    uint8_t actionId;
    Action action;
  };

  // Sucht die bekannte Protobuf-Aktion anhand von Feature- und Aktions-ID.
  static const Message* findMessage(uint8_t featureId, uint8_t actionId);
  // Prüft, ob die Metadaten eine unterstützte Protobuf-Nachricht beschreiben.
  static bool isProtoMessage(const Message& msg);
  // Prüft anhand des Nachrichten-Headers, ob die Daten eine Protobuf-Nachricht sind.
  static bool isProtoMessage(const uint8_t* data, size_t length);
  // Ordnet Feature- und Aktions-ID einer unterstützten Aktion zu.
  static Action getAction(uint8_t featureId, uint8_t actionId);

  // Dekodiert eine NotifyPresetStatus-Nachricht in die kompakte Gruppenstruktur.
  static bool decodePresetStatus(const uint8_t* data, size_t length,
                                 PresetStatus& out);

  /**
   * Map EnumPresetTitle → short label for OSD / terminal.
   * titleId 94 = USER_DEFINED_CUSTOM_NAME → use customName if non-empty.
   * Unknown IDs → "P&lt;n&gt;" into buf (bufLen >= 8).
   */
  // Liefert ein bekanntes Kurzlabel oder schreibt für unbekannte IDs ein Fallback.
  static const char* titleLabel(int32_t titleId,
                                const char* customName,
                                char* buf,
                                size_t bufLen);
};
