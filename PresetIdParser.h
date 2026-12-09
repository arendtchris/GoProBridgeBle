#pragma once
#include <stddef.h>
#include <stdint.h>

class PresetIdParser
{
public:
    static constexpr uint8_t MAX_PRESETS = 32;

    // Setzt alle zuvor erkannten Preset-IDs zurück.
    void clear();
    // Liest Preset-IDs aus einer F5/F2-Nachricht; false signalisiert ungültige Daten.
    bool parse(const uint8_t* data, size_t length);

    // Liefert die Zahl der beim letzten parse()-Aufruf erkannten IDs.
    uint8_t count() const { return count_; }
    // Liefert eine ID oder 0, wenn der angeforderte Index außerhalb des Ergebnisses liegt.
    uint32_t id(uint8_t index) const { return index < count_ ? ids_[index] : 0; }

private:
    // Verarbeitet eine Preset-Gruppe innerhalb der Nachricht.
    bool parseGroup(const uint8_t* data, size_t length);
    // Liest eine Preset-ID und fügt sie der Ergebnisliste hinzu.
    bool parsePreset(const uint8_t* data, size_t length);
    // Fügt eine bisher nicht gespeicherte ID hinzu, sofern noch Platz vorhanden ist.
    bool addId(uint32_t id);

    uint32_t ids_[MAX_PRESETS] = {};
    uint8_t count_ = 0;
};
