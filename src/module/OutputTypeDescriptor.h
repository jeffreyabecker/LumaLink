#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "ColorTypes.h"
#include "core/IPixelBus.h"
#include "util/Json.h"
#include "util/DispatchError.h"

namespace lumalink
{

namespace OutputErrorCode
{

static constexpr const char* DescriptorInvalid = "OUTPUT_DESCRIPTOR_INVALID";
static constexpr const char* BuilderNotFound = "OUTPUT_BUILDER_NOT_FOUND";
static constexpr const char* BuilderAmbiguous = "OUTPUT_BUILDER_AMBIGUOUS";

} // namespace OutputErrorCode

enum class OutputTypePropertyKind : uint8_t
{
    Boolean,
    Integer,
    String,
    Object,
    Array,
};

struct OutputTypePropertyMetadata
{
    std::string_view key;
    OutputTypePropertyKind kind = OutputTypePropertyKind::String;
    bool required = false;
    std::string_view title{};
    std::string_view description{};
    std::optional<int64_t> minimum = std::nullopt;
    std::optional<int64_t> maximum = std::nullopt;
    std::span<const std::string_view> enumValues{};
    std::string_view constValue{};
    std::string_view schemaOverride{};
};

struct OutputTypeMetadata
{
    std::string_view type;
    std::string_view description;
    std::span<const OutputTypePropertyMetadata> properties{};
    std::span<const std::string_view> resourceHints{};
};

class OutputTypeDescriptor
{
  protected:
    OutputTypeMetadata metadata_;

    explicit OutputTypeDescriptor(OutputTypeMetadata metadata) : metadata_(metadata) {}

  public:
    virtual ~OutputTypeDescriptor() = default;

    [[nodiscard]] virtual std::string_view type() const { return metadata_.type; }
    [[nodiscard]] virtual std::string_view description() const { return metadata_.description; }
    [[nodiscard]] virtual const OutputTypeMetadata& metadata() const { return metadata_; }

    [[nodiscard]] virtual bool matches(JsonObjectConst config) const = 0;

    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> build(JsonObjectConst config) const = 0;

    [[nodiscard]] virtual std::optional<MessageDispatchError> validate(JsonObjectConst config) const = 0;
};

} // namespace lumalink
