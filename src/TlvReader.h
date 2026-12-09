#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

class TlvReader
{
public:
  // Initialisiert einen Leser über einen unveränderlichen TLV-Datenbereich.
  TlvReader(const uint8_t* data, size_t length)
      : data_(data), length_(length), pos_(0)
  {
  }

  // Liest ein Byte und rückt die Position vor; false signalisiert das Datenende.
  bool readByte(uint8_t& value)
  {
    if (pos_ >= length_)
      return false;

    value = data_[pos_++];
    return true;
  }

  // Gibt einen Zeiger auf `length` Bytes zurück und überspringt sie im Eingabestrom.
  bool readBytes(const uint8_t*& data, size_t length)
  {
    if (pos_ + length > length_)
      return false;

    data = data_ + pos_;
    pos_ += length;
    return true;
  }

  // Liest ein längenkodiertes Byte-String-Feld bis zur angegebenen Maximallänge.
  bool readString(std::string& dest, uint8_t maxLength = 64)
  {
    uint8_t length;

    if (!readByte(length))
      return false;

    if (length > maxLength)
      return false;

    const uint8_t* value;
    if (!readBytes(value, length))
      return false;

    dest.assign(reinterpret_cast<const char*>(value), length);
    return true;
  }

  // Liest Typ, Byte-Länge und Wert eines einzelnen TLV-Eintrags.
  bool read(uint8_t& type, const uint8_t*& value, uint8_t& length)
  {
    if (!readByte(type))
      return false;

    if (!readByte(length))
      return false;

    return readBytes(value, length);
  }

  // Überspringt Bytes, sofern der angeforderte Bereich vollständig vorhanden ist.
  bool skip(size_t length)
  {
    if (pos_ + length > length_)
      return false;

    pos_ += length;
    return true;
  }

  // Liefert den aktuellen Leseoffset relativ zum Eingabebeginn.
  size_t position() const
  {
    return pos_;
  }

  // Liefert die Zahl der noch nicht gelesenen Bytes.
  size_t remaining() const
  {
    return length_ - pos_;
  }

private:
  const uint8_t* data_;
  size_t length_;
  size_t pos_;
};
