#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <string>
#include <utility>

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

class String
{
  public:
    String() = default;

    String(const char* value) : value_(value != nullptr ? value : "") {}

    String(const std::string& value) : value_(value) {}

    String(std::string&& value) : value_(std::move(value)) {}

    String& operator+=(const char* value)
    {
        if (value != nullptr)
        {
            value_ += value;
        }

        return *this;
    }

    String& operator+=(char value)
    {
        value_ += value;
        return *this;
    }

    String& operator+=(const String& value)
    {
        value_ += value.value_;
        return *this;
    }

    [[nodiscard]] bool endsWith(const char* suffix) const
    {
        if (suffix == nullptr)
        {
            return false;
        }

        const std::string suffixString(suffix);
        if (suffixString.size() > value_.size())
        {
            return false;
        }

        return std::equal(suffixString.rbegin(), suffixString.rend(), value_.rbegin());
    }

    [[nodiscard]] const char* c_str() const { return value_.c_str(); }

    [[nodiscard]] std::size_t length() const { return value_.size(); }

    [[nodiscard]] bool empty() const { return value_.empty(); }

    [[nodiscard]] const std::string& stdString() const { return value_; }

  private:
    std::string value_;
};

inline String operator+(const String& left, const char* right)
{
    String combined(left);
    combined += right;
    return combined;
}

inline bool operator==(const String& left, const char* right)
{
    return left.stdString() == (right != nullptr ? right : "");
}

inline unsigned long& arduinoMillisStorage()
{
    static unsigned long currentMillis = 0;
    return currentMillis;
}

inline unsigned long millis()
{
    return arduinoMillisStorage();
}

inline void setMillis(unsigned long value)
{
    arduinoMillisStorage() = value;
}