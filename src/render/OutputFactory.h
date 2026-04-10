#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>

#include <functional>

#include "module/OutputTypeDescriptor.h"

namespace lumalink
{

class Logger;
class ICreateOutputBusses
{
  public:
    virtual ~ICreateOutputBusses() = default;
    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> buildBus(const OutputDefinition& config) const = 0;
};
struct OutputDefinitionVariant
{
    virtual ~OutputDefinitionVariant() = default;

    [[nodiscard]] bool operator==(const OutputDefinitionVariant& other) const = default;
};

struct OutputDefinition
{
    std::string key;
    std::optional<std::string> title = std::nullopt;
    std::optional<bool> enabled = std::nullopt;
    std::optional<uint32_t> length = std::nullopt;
    std::string type;
    std::any variant{};

    OutputDefinition() = default;

    template <typename TVariant> [[nodiscard]] const TVariant* tryAs() const
    {
        return std::any_cast<TVariant>(&variant);
    }
};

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

    [[nodiscard]] virtual std::string_view type() const { return type_; }
    [[nodiscard]] virtual std::string_view description() const { return description_; }

    [[nodiscard]] virtual json::expected<std::any> decode(const OutputDefinition& definition,
                                                          JsonObjectConst config) const = 0;
    virtual json::expected_void encode(const std::any& output, JsonVariant destination) const = 0;

    [[nodiscard]] virtual json::expected_void emitSchema(JsonVariant destination) const = 0;

    virtual std::unique_ptr<lw::IPixelBus<lw::Color>> build(const OutputDefinition& output) const = 0;
};

class IDescribeOutputTypes
{
  public:
    virtual ~IDescribeOutputTypes() = default;
    [[nodiscard]] virtual std::vector<const OutputTypeDescriptor*> descriptors() const = 0;
};

class OutputFactory : public ICreateOutputBusses, public IDescribeOutputTypes
{
  public:
    explicit OutputFactory(Logger* logger = nullptr);
    ~OutputFactory() override;

    [[nodiscard]] bool registerOutputType(OutputTypeDescriptor& descriptor);
    void clearDescriptors();

    [[nodiscard]] const OutputTypeDescriptor* findDescriptor(std::string_view type) const;
    [[nodiscard]] virtual std::unique_ptr<lw::IPixelBus<lw::Color>>
    buildBus(const OutputDefinition& config) const override;
    [[nodiscard]] std::vector<const OutputTypeDescriptor*> descriptors() const override;

  private:
    Logger* logger_ = nullptr;
    std::map<std::string, std::reference_wrapper<OutputTypeDescriptor>> builders_{};
};

} // namespace lumalink