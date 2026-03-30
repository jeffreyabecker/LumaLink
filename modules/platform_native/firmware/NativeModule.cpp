#include "modules/platform_native/firmware/NativeModule.h"
#include "platform/HttpServerAdvancedCompat.h"

#if defined(_WIN32)
#include <httpadv/v1/platform/windows/WindowsSocketTransport.h>
#else
#include <httpadv/v1/platform/posix/PosixSocketTransport.h>
#endif

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include "buses/ReferenceBus.h"
#include "colors/Color.h"
#include "protocols/Ws2812xProtocol.h"
#include "render/OutputFactory.h"
#include "transports/Transports.h"

namespace PicoLED
{

namespace
{

// File-local output builder helpers.

using OneWireRgbProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgb8Color>;
using OneWireRgbwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbw8Color>;
using OneWireRgbcwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbcw8Color>;
constexpr std::array<const char*, 6> RgbOrders = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};
constexpr std::array<const char*, 7> RgbwOrders = {"GRBW", "RGBW", "BRGW", "RBGW", "BGRW", "GBRW", "WRGB"};
constexpr std::array<const char*, 3> RgbcwOrders = {"RGBCW", "GRBCW", "BGRCW"};

[[nodiscard]] const char* stableOrderCString(const std::string_view order,
                                             const std::span<const char* const> validOrders)
{
    for (const char* candidate : validOrders)
    {
        if (order == candidate)
        {
            return candidate;
        }
    }

    return nullptr;
}

[[nodiscard]] const char* stableColorOrderCString(const OutputDescriptor& descriptor)
{
    if (descriptor.protocolColorModel == "rgb")
    {
        return stableOrderCString(descriptor.colorOrder,
                                  std::span<const char* const>{RgbOrders.data(), RgbOrders.size()});
    }

    if (descriptor.protocolColorModel == "rgbw")
    {
        return stableOrderCString(descriptor.colorOrder,
                                  std::span<const char* const>{RgbwOrders.data(), RgbwOrders.size()});
    }

    if (descriptor.protocolColorModel == "rgbcw")
    {
        return stableOrderCString(descriptor.colorOrder,
                                  std::span<const char* const>{RgbcwOrders.data(), RgbcwOrders.size()});
    }

    return nullptr;
}

template <typename TProtocol>
[[nodiscard]] typename TProtocol::SettingsType normalizeProtocolSettings(typename TProtocol::SettingsType settings)
{
    using SettingsType = typename TProtocol::SettingsType;

    if constexpr (requires(SettingsType value) { SettingsType::template normalizeForColor<Color>(value); })
    {
        return SettingsType::template normalizeForColor<Color>(std::move(settings));
    }

    return settings;
}

template <typename TProtocol, typename TTransport>
[[nodiscard]] std::unique_ptr<lw::protocols::IProtocol<Color>>
makeProtocol(const uint32_t pixelCount, typename TProtocol::SettingsType settings, TTransport& transport)
{
    const uint16_t protocolPixelCount =
        static_cast<uint16_t>(std::min<uint32_t>(pixelCount, std::numeric_limits<uint16_t>::max()));

    if constexpr (std::is_constructible_v<TProtocol, uint16_t, typename TProtocol::SettingsType>)
    {
        return std::make_unique<TProtocol>(protocolPixelCount, std::move(settings));
    }

    if constexpr (std::is_constructible_v<TProtocol, uint16_t, typename TProtocol::SettingsType, TTransport&>)
    {
        return std::make_unique<TProtocol>(protocolPixelCount, std::move(settings), transport);
    }

    return nullptr;
}

[[nodiscard]] lw::protocols::Ws2812xProtocolSettings makeWs2812xSettings(const OutputDescriptor& descriptor)
{
    lw::protocols::Ws2812xProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    settings.timing = lw::transports::OneWireTiming{
        descriptor.timing.t0hNs,
        descriptor.timing.t0lNs,
        descriptor.timing.t1hNs,
        descriptor.timing.t1lNs,
        descriptor.timing.resetNs,
        descriptor.timing.cadence == OneWireCadence::FourStep ? lw::transports::EncodedClockDataBitPattern::FourStep
                                                              : lw::transports::EncodedClockDataBitPattern::ThreeStep,
    };
    settings.idleHigh = descriptor.idleHigh;
    return settings;
}

std::mutex g_nativeOutputConsoleMutex;

[[nodiscard]] std::string escapeJson(const std::string_view value)
{
    std::string escaped;
    escaped.reserve(value.size());

    for (const char ch : value)
    {
        switch (ch)
        {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += ch;
                break;
        }
    }

    return escaped;
}

class NativeConsoleWritable
{
  public:
    void beginFrame(const std::string_view outputKey)
    {
        outputKey_.assign(outputKey);
        payload_.clear();
        frameActive_ = true;
    }

    size_t write(const uint8_t* data, const size_t length)
    {
        if (!frameActive_ || data == nullptr || length == 0)
        {
            return 0;
        }

        payload_.append(reinterpret_cast<const char*>(data), length);
        return length;
    }

    void endFrame()
    {
        if (!frameActive_)
        {
            return;
        }

        std::scoped_lock lock(g_nativeOutputConsoleMutex);
        std::cout << "{\"type\":\"native-output-frame\",\"output\":\"" << escapeJson(outputKey_)
                  << "\",\"kind\":\"strip\",\"encoding\":\"hex\",\"payload\":\"" << escapeJson(payload_) << "\"}"
                  << std::endl;

        payload_.clear();
        frameActive_ = false;
    }

  private:
    std::string outputKey_{};
    std::string payload_{};
    bool frameActive_ = false;
};

class NativeConsoleTransport final : public lw::transports::ITransport
{
  public:
    explicit NativeConsoleTransport(std::string outputKey)
        : outputKey_(std::move(outputKey)), transport_(makeSettings(writable_))
    {
    }

    void begin() override { transport_.begin(); }

    void beginTransaction() override
    {
        writable_.beginFrame(outputKey_);
        transport_.beginTransaction();
    }

    void transmitBytes(lw::span<uint8_t> data) override { transport_.transmitBytes(data); }

    void endTransaction() override
    {
        transport_.endTransaction();
        writable_.endFrame();
    }

    [[nodiscard]] bool isReadyToUpdate() const override { return transport_.isReadyToUpdate(); }

  private:
    [[nodiscard]] static lw::transports::PrintTransportSettingsT<NativeConsoleWritable>
    makeSettings(NativeConsoleWritable& writable)
    {
        lw::transports::PrintTransportSettingsT<NativeConsoleWritable> settings{};
        settings.output = &writable;
        settings.asciiOutput = true;
        settings.debugOutput = false;
        settings.identifier = nullptr;
        return settings;
    }

    NativeConsoleWritable writable_{};
    std::string outputKey_{};
    lw::transports::PrintTransportT<NativeConsoleWritable> transport_;
};

template <typename TProtocol>
[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> makeNativePrintStripBus(const OutputDescriptor& descriptor,
                                                                            typename TProtocol::SettingsType settings)
{
    const auto normalizedProtocolSettings = normalizeProtocolSettings<TProtocol>(std::move(settings));
    auto transport = std::make_unique<NativeConsoleTransport>(descriptor.key);
    auto protocol = makeProtocol<TProtocol>(descriptor.length, normalizedProtocolSettings, *transport);
    auto bus =
        std::make_unique<lw::busses::ReferenceBus<Color>>(descriptor.length, std::move(protocol), std::move(transport));
    bus->begin();
    return bus;
}

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildPrintStripOutput(const OutputDescriptor& descriptor)
{
    const auto settings = makeWs2812xSettings(descriptor);

    if (descriptor.protocolColorModel == "rgb")
    {
        return makeNativePrintStripBus<OneWireRgbProtocol>(descriptor, settings);
    }

    if (descriptor.protocolColorModel == "rgbw")
    {
        return makeNativePrintStripBus<OneWireRgbwProtocol>(descriptor, settings);
    }

    if (descriptor.protocolColorModel == "rgbcw")
    {
        return makeNativePrintStripBus<OneWireRgbcwProtocol>(descriptor, settings);
    }

    return nullptr;
}

[[nodiscard]] bool registerNativeOutputBuilders(OutputFactory& outputFactory)
{
    return outputFactory.registerBuilder("print", buildPrintStripOutput);
}

} // namespace

// NativeModule lifecycle.
NativeModule::NativeModule() : Module(ModuleName, StartupRequiredRank, true)
{
}

bool NativeModule::initialize(ServiceRegistry& services)
{
    if (registered_)
    {
        services.set(ServiceRegistry::HttpTransportFactoryServiceTag, transportFactory_.get());
        return true;
    }

    OutputFactory* outputFactory = services.find<OutputFactory>(ServiceRegistry::OutputFactoryServiceTag);
    if (outputFactory == nullptr)
    {
        return false;
    }

#if defined(_WIN32)
    transportFactory_ = std::make_unique<httpadv::v1::platform::windows::NativeSocketTransportFactory>();
#else
    transportFactory_ = std::make_unique<httpadv::v1::platform::posix::NativeSocketTransportFactory>();
#endif
    if (transportFactory_ == nullptr)
    {
        return false;
    }

    services.set(ServiceRegistry::HttpTransportFactoryServiceTag, transportFactory_.get());

    registered_ = registerNativeOutputBuilders(*outputFactory);

    return registered_;
}

bool NativeModule::configure(ServiceRegistry& services)
{
    if (transportFactory_ != nullptr)
    {
        services.set(ServiceRegistry::HttpTransportFactoryServiceTag, transportFactory_.get());
    }

    return registered_;
}

} // namespace PicoLED
