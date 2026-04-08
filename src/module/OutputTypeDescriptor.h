#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "colors/Color.h"
#include "core/PixelView.h"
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
    std::string key;
    OutputTypePropertyKind kind = OutputTypePropertyKind::String;
    bool required = false;
    std::optional<std::string> title = std::nullopt;
    std::optional<std::string> description = std::nullopt;
    std::optional<int64_t> minimum = std::nullopt;
    std::optional<int64_t> maximum = std::nullopt;
    std::vector<std::string> enumValues{};
    std::optional<std::string> constValue = std::nullopt;
    std::optional<std::string> schemaOverride = std::nullopt;

    [[nodiscard]] bool operator==(const OutputTypePropertyMetadata& other) const = default;
};

struct OutputTypeMetadata
{
    std::string type;
    std::string description;
    std::vector<OutputTypePropertyMetadata> properties{};
    std::vector<std::string> resourceHints{};

    [[nodiscard]] bool operator==(const OutputTypeMetadata& other) const = default;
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
