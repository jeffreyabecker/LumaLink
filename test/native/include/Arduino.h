#pragma once

#include <cstddef>
#include <cstdint>

class Print
{
  public:
    virtual std::size_t write(uint8_t value) { return write(&value, 1); }

    virtual std::size_t write(const uint8_t* buffer, std::size_t size) = 0;
};

namespace arduino
{

class Stream : public ::Print
{
  public:
    virtual int available() = 0;
    virtual int read() = 0;
    virtual int peek() = 0;
};

} // namespace arduino
