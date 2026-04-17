#pragma once

#include <ArduinoJson.h>
#include <LumaLinkJson.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/IPixelBus.h"
#include "colors/Color.h"
#include "module/OutputTypeDtos.h"

namespace lumalink
{

class OutputTypeDescriptor
{
  protected:
    std::string type_;
    std::string description_;

    explicit OutputTypeDescriptor(std::string type, std::string description)
        : type_(std::move(type)), description_(std::move(description))
    {
    }

  public:
    virtual ~OutputTypeDescriptor() = default;

    virtual std::string_view type() const { return type_; }
    virtual std::string_view description() const { return description_; }

    virtual json::expected<std::any> decode(const OutputDefinition& definition, JsonObjectConst config) const = 0;
    virtual json::expected_void encode(const std::any& output, JsonVariant destination) const = 0;

    virtual json::expected_void emitSchema(JsonVariant destination) const = 0;

    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const = 0;
};

class IDescribeOutputTypes
{
  public:
    virtual ~IDescribeOutputTypes() = default;
    virtual std::vector<const OutputTypeDescriptor*> descriptors() const = 0;
};

} // namespace lumalink
