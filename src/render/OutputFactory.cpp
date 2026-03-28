#include "render/OutputFactory.h"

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

#include "PicoLedBuild.h"
#include "buses/PixelBus.h"
#include "buses/ReferenceBus.h"
#include "buses/ReferenceLightBus.h"
#include "colors/Color.h"
#include "protocols/DotStarProtocol.h"
#include "protocols/Lpd6803Protocol.h"
#include "protocols/Lpd8806Protocol.h"
#include "protocols/P9813Protocol.h"
#include "protocols/Tm1814Protocol.h"
#include "protocols/Ws2801Protocol.h"
#include "protocols/Ws2812xProtocol.h"
#include "transports/Transports.h"

namespace PicoLED
{

using BuiltinStripTransport = lw::busses::PlatformDefaultTransport;
using BuiltinStripTransportSettings = lw::busses::PlatformDefaultTransportSettings;
using BuiltinLightDriver = lw::transports::PlatformDefaultLightDriver<Color>;
using BuiltinLightDriverSettings = typename BuiltinLightDriver::LightDriverSettingsType;

namespace
{

using OneWireRgbProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgb8Color>;
using OneWireRgbwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbw8Color>;
using OneWireRgbcwProtocol = lw::protocols::Ws2812xProtocol<Color, lw::Rgbcw8Color>;
constexpr std::array<char, 5> LightChannels = {'R', 'G', 'B', 'W', 'C'};
constexpr std::array<const char*, 6> RgbOrders = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};
constexpr std::array<const char*, 7> RgbwOrders = {"GRBW", "RGBW", "BRGW", "RBGW", "BGRW", "GBRW", "WRGB"};
constexpr std::array<const char*, 3> RgbcwOrders = {"RGBCW", "GRBCW", "BGRCW"};

#if PICOLED_ENTRY_NATIVE_APP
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
    void beginFrame(const std::string_view outputKey, const std::string_view outputKind)
    {
        outputKey_.assign(outputKey);
        outputKind_.assign(outputKind);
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
        std::cout << "{\"type\":\"native-output-frame\",\"output\":\"" << escapeJson(outputKey_) << "\",\"kind\":\""
                  << escapeJson(outputKind_) << "\",\"encoding\":\"hex\",\"payload\":\"" << escapeJson(payload_)
                  << "\"}" << std::endl;

        payload_.clear();
        frameActive_ = false;
    }

  private:
    std::string outputKey_{};
    std::string outputKind_{};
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
        writable_.beginFrame(outputKey_, "strip");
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

class NativeConsoleLightDriver final : public lw::transports::ILightDriver<Color>
{
  public:
    explicit NativeConsoleLightDriver(std::string outputKey)
        : outputKey_(std::move(outputKey)), driver_(makeSettings(writable_))
    {
    }

    void begin() override { driver_.begin(); }

    [[nodiscard]] bool isReadyToUpdate() const override { return driver_.isReadyToUpdate(); }

    void write(const Color& color) override
    {
        writable_.beginFrame(outputKey_, "light");
        driver_.write(color);
        writable_.endFrame();
    }

  private:
    [[nodiscard]] static lw::transports::PrintLightDriverSettingsT<NativeConsoleWritable>
    makeSettings(NativeConsoleWritable& writable)
    {
        lw::transports::PrintLightDriverSettingsT<NativeConsoleWritable> settings{};
        settings.output = &writable;
        settings.asciiOutput = true;
        settings.debugOutput = false;
        settings.identifier = nullptr;
        return settings;
    }

    NativeConsoleWritable writable_{};
    std::string outputKey_{};
    lw::transports::PrintLightDriverT<Color, NativeConsoleWritable> driver_;
};
#endif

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

template <typename TProtocol, typename TTransportSettings>
[[nodiscard]] TTransportSettings normalizeTransportSettings(TTransportSettings settings, const uint32_t pixelCount,
                                                            const typename TProtocol::SettingsType& protocolSettings)
{
    using SettingsType = typename TProtocol::SettingsType;
    const lw::PixelCount protocolPixelCount =
        static_cast<lw::PixelCount>(std::min<uint32_t>(pixelCount, std::numeric_limits<lw::PixelCount>::max()));

    if constexpr (requires(const SettingsType& protocol, TTransportSettings& transport) {
                      TProtocol::normalizeTransportSettings(protocolPixelCount, protocol, transport);
                  })
    {
        TProtocol::normalizeTransportSettings(protocolPixelCount, protocolSettings, settings);
    }

    if constexpr (requires(const SettingsType& protocol, TTransportSettings& transport) {
                      SettingsType::applyTransportDefaults(protocol, transport);
                  })
    {
        SettingsType::applyTransportDefaults(protocolSettings, settings);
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

#if !PICOLED_ENTRY_NATIVE_APP
[[nodiscard]] BuiltinLightDriverSettings normalizeLightDriverSettings(BuiltinLightDriverSettings settings)
{
    if constexpr (requires(BuiltinLightDriverSettings value) { BuiltinLightDriverSettings::normalize(value); })
    {
        return BuiltinLightDriverSettings::normalize(std::move(settings));
    }

    return settings;
}
#endif

[[nodiscard]] lw::transports::OneWireTiming toLumaWireTiming(const OneWireTimingConfig& timing)
{
    return lw::transports::OneWireTiming{
        timing.t0hNs,
        timing.t0lNs,
        timing.t1hNs,
        timing.t1lNs,
        timing.resetNs,
        timing.cadence == OneWireCadence::FourStep ? lw::transports::EncodedClockDataBitPattern::FourStep
                                                   : lw::transports::EncodedClockDataBitPattern::ThreeStep,
    };
}

[[nodiscard]] BuiltinStripTransportSettings makeStripTransportSettings(const OutputDescriptor& descriptor)
{
    BuiltinStripTransportSettings settings{};

#if defined(ARDUINO_ARCH_RP2040) && PICOLED_PLATFORM_ARDUINO
    settings.dataPin = descriptor.pins.empty() ? -1 : descriptor.pins.front();
    settings.clockPin = descriptor.pins.size() == 2 ? descriptor.pins[1] : -1;
    settings.invert = descriptor.invertedOutput;
    settings.pioIndex = descriptor.pioUnit;
    if (descriptor.frequencyKHz.has_value())
    {
        settings.clockRateHz = *descriptor.frequencyKHz * 1000U;
    }
#else
    (void)descriptor;
#endif

    return settings;
}

[[nodiscard]] lw::protocols::Ws2812xProtocolSettings makeWs2812xSettings(const OutputDescriptor& descriptor)
{
    lw::protocols::Ws2812xProtocolSettings settings{};
    settings.channelOrder = stableColorOrderCString(descriptor);
    settings.timing = toLumaWireTiming(descriptor.timing);
    settings.idleHigh = descriptor.idleHigh;
    return settings;
}

template <typename TProtocol>
[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> makeStripBus(const OutputDescriptor& descriptor,
                                                                 typename TProtocol::SettingsType settings)
{
    const auto normalizedProtocolSettings = normalizeProtocolSettings<TProtocol>(std::move(settings));
    const auto normalizedTransportSettings = normalizeTransportSettings<TProtocol>(
        makeStripTransportSettings(descriptor), descriptor.length, normalizedProtocolSettings);
    auto transport = std::make_unique<BuiltinStripTransport>(normalizedTransportSettings);
    auto protocol = makeProtocol<TProtocol>(descriptor.length, normalizedProtocolSettings, *transport);
    auto bus =
        std::make_unique<lw::busses::ReferenceBus<Color>>(descriptor.length, std::move(protocol), std::move(transport));
    bus->begin();
    return bus;
}

#if PICOLED_ENTRY_NATIVE_APP
template <typename TProtocol>
[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> makeNativeConsoleStripBus(const OutputDescriptor& descriptor,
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
#endif

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildStripOutput(const OutputDescriptor& descriptor)
{
    if (descriptor.type == "Ws2812x" || descriptor.type == "Tm1829")
    {
        const auto settings = makeWs2812xSettings(descriptor);

        if (descriptor.protocolColorModel == "rgb")
        {
#if PICOLED_ENTRY_NATIVE_APP
            return makeNativeConsoleStripBus<OneWireRgbProtocol>(descriptor, settings);
#else
            return makeStripBus<OneWireRgbProtocol>(descriptor, settings);
#endif
        }

        if (descriptor.protocolColorModel == "rgbw")
        {
#if PICOLED_ENTRY_NATIVE_APP
            return makeNativeConsoleStripBus<OneWireRgbwProtocol>(descriptor, settings);
#else
            return makeStripBus<OneWireRgbwProtocol>(descriptor, settings);
#endif
        }

        if (descriptor.protocolColorModel == "rgbcw")
        {
#if PICOLED_ENTRY_NATIVE_APP
            return makeNativeConsoleStripBus<OneWireRgbcwProtocol>(descriptor, settings);
#else
            return makeStripBus<OneWireRgbcwProtocol>(descriptor, settings);
#endif
        }

        return nullptr;
    }

    if (descriptor.type == "Tm1814")
    {
        lw::protocols::Tm1814ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
        settings.timing = toLumaWireTiming(descriptor.timing);
#if PICOLED_ENTRY_NATIVE_APP
        return makeNativeConsoleStripBus<lw::protocols::Tm1814ProtocolT<Color>>(descriptor, settings);
#else
        return makeStripBus<lw::protocols::Tm1814ProtocolT<Color>>(descriptor, settings);
#endif
    }

    if (descriptor.type == "DotStar")
    {
        lw::protocols::Apa102ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
#if PICOLED_ENTRY_NATIVE_APP
        return makeNativeConsoleStripBus<lw::protocols::Apa102Protocol<Color, lw::Rgb8Color>>(descriptor, settings);
#else
        return makeStripBus<lw::protocols::Apa102Protocol<Color, lw::Rgb8Color>>(descriptor, settings);
#endif
    }

    if (descriptor.type == "Lpd8806")
    {
        lw::protocols::Lpd8806ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
#if PICOLED_ENTRY_NATIVE_APP
        return makeNativeConsoleStripBus<lw::protocols::Lpd8806ProtocolT<Color>>(descriptor, settings);
#else
        return makeStripBus<lw::protocols::Lpd8806ProtocolT<Color>>(descriptor, settings);
#endif
    }

    if (descriptor.type == "Lpd6803")
    {
        lw::protocols::Lpd6803ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
#if PICOLED_ENTRY_NATIVE_APP
        return makeNativeConsoleStripBus<lw::protocols::Lpd6803ProtocolT<Color>>(descriptor, settings);
#else
        return makeStripBus<lw::protocols::Lpd6803ProtocolT<Color>>(descriptor, settings);
#endif
    }

    if (descriptor.type == "Ws2801")
    {
        lw::protocols::Ws2801ProtocolSettings settings{};
        settings.channelOrder = stableColorOrderCString(descriptor);
#if PICOLED_ENTRY_NATIVE_APP
        return makeNativeConsoleStripBus<lw::protocols::Ws2801ProtocolT<Color, lw::Rgb8Color>>(descriptor, settings);
#else
        return makeStripBus<lw::protocols::Ws2801ProtocolT<Color, lw::Rgb8Color>>(descriptor, settings);
#endif
    }

    if (descriptor.type == "P9813")
    {
        lw::protocols::P9813ProtocolSettings settings{};
#if PICOLED_ENTRY_NATIVE_APP
        return makeNativeConsoleStripBus<lw::protocols::P9813ProtocolT<Color>>(descriptor, settings);
#else
        return makeStripBus<lw::protocols::P9813ProtocolT<Color>>(descriptor, settings);
#endif
    }

    return nullptr;
}

#if !PICOLED_ENTRY_NATIVE_APP
[[nodiscard]] BuiltinLightDriverSettings makeLightDriverSettings(const OutputDescriptor& descriptor)
{
    BuiltinLightDriverSettings settings{};

#if defined(ARDUINO_ARCH_RP2040) && PICOLED_PLATFORM_ARDUINO
    settings.pins['R'] = -1;
    settings.pins['G'] = -1;
    settings.pins['B'] = -1;
    settings.pins['W'] = -1;
    settings.pins['C'] = -1;

    for (const char channel : LightChannels)
    {
        const auto pinIterator = descriptor.channelPins.find(channel);
        settings.pins[channel] =
            pinIterator != descriptor.channelPins.end() ? static_cast<int>(pinIterator->second) : -1;
    }
#else
    (void)descriptor;
#endif

    return settings;
}
#endif

[[nodiscard]] std::unique_ptr<lw::IPixelBus<Color>> buildLightOutput(const OutputDescriptor& descriptor)
{
#if PICOLED_ENTRY_NATIVE_APP
    auto driver = std::make_unique<NativeConsoleLightDriver>(descriptor.key);
    auto bus = std::make_unique<lw::busses::ReferenceLightBus<Color>>(std::move(driver));
    bus->begin();
    return bus;
#else
    auto driver =
        std::make_unique<BuiltinLightDriver>(normalizeLightDriverSettings(makeLightDriverSettings(descriptor)));
    auto bus = std::make_unique<lw::busses::ReferenceLightBus<Color>>(std::move(driver));
    bus->begin();
    return bus;
#endif
}

} // namespace
std::unique_ptr<lw::IPixelBus<Color>> OutputFactory::buildBus(const OutputDescriptor& descriptor, Logger* logger)
{
    (void)logger;
    switch (descriptor.kind)
    {
        case OutputKind::Strip:
            return buildStripOutput(descriptor);

        case OutputKind::Light:
            return buildLightOutput(descriptor);
    }

    return nullptr;
}

} // namespace PicoLED
