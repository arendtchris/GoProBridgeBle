#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

class TlvReader
{
public:
  TlvReader(const uint8_t* data, size_t length)
      : data_(data), length_(length), pos_(0)
  {
  }

  bool readByte(uint8_t& value)
  {
    if (pos_ >= length_)
      return false;

    value = data_[pos_++];
    return true;
  }

  bool readBytes(const uint8_t*& data, size_t length)
  {
    if (pos_ + length > length_)
      return false;

    data = data_ + pos_;
    pos_ += length;
    return true;
  }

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

  bool read(uint8_t& type, const uint8_t*& value, uint8_t& length)
  {
    if (!readByte(type))
      return false;

    if (!readByte(length))
      return false;

    return readBytes(value, length);
  }

  bool skip(size_t length)
  {
    if (pos_ + length > length_)
      return false;

    pos_ += length;
    return true;
  }

  size_t position() const
  {
    return pos_;
  }

  size_t remaining() const
  {
    return length_ - pos_;
  }

private:
  const uint8_t* data_;
  size_t length_;
  size_t pos_;
};
