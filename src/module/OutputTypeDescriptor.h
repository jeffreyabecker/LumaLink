#pragma once

// Descriptor interface for output types. Modules own descriptor instances; OutputFactory
// stores non-owning references to these descriptors.

#include <string_view>
#include <memory>
#include <optional>

namespace lw
{
template <typename T> class IPixelBus;
}
struct Color;
struct JsonObjectConst;      // forward-declare the project's JSON view type
struct MessageDispatchError; // forward-declare error type used by dispatch/validation

namespace module
{

class OutputTypeDescriptor
{
  protected:
    std::string_view _type;
    std::string_view _description;

    OutputTypeDescriptor(std::string_view type, std::string_view description) : _type(type), _description(description)
    {
    }

  public:
    virtual ~OutputTypeDescriptor() = default;

    virtual std::string_view type() const { return _type; }
    virtual std::string_view description() const { return _description; }

    // Build an output instance for this descriptor. Returns a unique_ptr to the pixel bus.
    virtual std::unique_ptr<lw::IPixelBus<Color>> build(const JsonObjectConst& config) = 0;

    // Validate the provided JSON config for this output type. Return std::nullopt on success,
    // otherwise return a MessageDispatchError describing the problem.
    virtual std::optional<MessageDispatchError> validate(const JsonObjectConst& config) = 0;

    // Optional: return a JSON schema fragment or human-readable schema reference.
    virtual std::string_view configSchema() const { return {}; }
};

} // namespace module
