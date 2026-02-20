#pragma once
#include <NeoPixelBus.h>
#include <type_traits>
#include "ColorOrder.h"
namespace PicoLED
{

    // =========================================================================
    // One-wire addressable buses — RP2040/RP2350 PIO + DMA methods
    //
    // Auto     = auto-select PIO instance at runtime (dynamic channel)
    // Pio0/1/2 = bind to a specific PIO block
    // =========================================================================

    namespace DefaultColorOrder
    {
        static constexpr ColorOrder Ws2812x = ColorOrder::GRB;

        static constexpr ColorOrder Tm1814 = ColorOrder::WRGB;
        static constexpr ColorOrder Tm1829 = ColorOrder::BRG;
        static constexpr ColorOrder Ucs8903 = ColorOrder::RGB;
        static constexpr ColorOrder Ucs8904 = ColorOrder::RGBW;

        static constexpr ColorOrder DotStar = ColorOrder::BGR;
        static constexpr ColorOrder Lpd8806 = ColorOrder::GRB;
        static constexpr ColorOrder Lpd6803 = ColorOrder::GRB;
        static constexpr ColorOrder Ws2801 = ColorOrder::RBG;
        static constexpr ColorOrder P9813 = ColorOrder::BGR;
    }

    template <ColorOrder TColorOrder>
    struct RgbFeatureSelector
    {
        static_assert(
            TColorOrder == ColorOrder::GRB || TColorOrder == ColorOrder::RGB ||
                TColorOrder == ColorOrder::BRG || TColorOrder == ColorOrder::RBG ||
                TColorOrder == ColorOrder::BGR || TColorOrder == ColorOrder::GBR,
            "Unsupported RGB color order for this chip type.");

        using Type = std::conditional_t <
                         TColorOrder ==
                     ColorOrder::RGB,
              NeoRgbFeature,
              std::conditional_t<
                  TColorOrder == ColorOrder::BRG,
                  NeoBrgFeature,
                  std::conditional_t<
                      TColorOrder == ColorOrder::RBG,
                      NeoRbgFeature,
                      std::conditional_t<
                          TColorOrder == ColorOrder::BGR,
                          NeoBgrFeature,
                          std::conditional_t<TColorOrder == ColorOrder::GBR, NeoGbrFeature, NeoGrbFeature>>>>;
    };

    template <ColorOrder TColorOrder>
    struct RgbwFeatureSelector
    {
        static_assert(
            TColorOrder == ColorOrder::GRBW || TColorOrder == ColorOrder::RGBW ||
                TColorOrder == ColorOrder::BRGW || TColorOrder == ColorOrder::RBGW ||
                TColorOrder == ColorOrder::BGRW || TColorOrder == ColorOrder::GBRW ||
                TColorOrder == ColorOrder::WRGB,
            "Unsupported RGBW color order for this chip type.");

        using Type = std::conditional_t <
                         TColorOrder ==
                     ColorOrder::RGBW,
              NeoRgbwFeature,
              std::conditional_t<
                  TColorOrder == ColorOrder::BRGW,
                  NeoBrgwFeature,
                  std::conditional_t<
                      TColorOrder == ColorOrder::RBGW,
                      NeoRbgwFeature,
                      std::conditional_t<
                          TColorOrder == ColorOrder::BGRW,
                          NeoBgrwFeature,
                          std::conditional_t<
                              TColorOrder == ColorOrder::GBRW,
                              NeoGbrwFeature,
                              std::conditional_t<TColorOrder == ColorOrder::WRGB, NeoWrgbFeature, NeoGrbwFeature>>>>>;
    };

    template <ColorOrder TColorOrder>
    struct DotStarFeatureSelector
    {
        static_assert(
            TColorOrder == ColorOrder::GRB || TColorOrder == ColorOrder::RGB ||
                TColorOrder == ColorOrder::BRG || TColorOrder == ColorOrder::RBG ||
                TColorOrder == ColorOrder::BGR || TColorOrder == ColorOrder::GBR,
            "Unsupported DotStar color order.");

        using Type = std::conditional_t <
                         TColorOrder ==
                     ColorOrder::RGB,
              DotStarRgbFeature,
              std::conditional_t<
                  TColorOrder == ColorOrder::BRG,
                  DotStarBrgFeature,
                  std::conditional_t<
                      TColorOrder == ColorOrder::RBG,
                      DotStarRbgFeature,
                      std::conditional_t<
                          TColorOrder == ColorOrder::BGR,
                          DotStarBgrFeature,
                          std::conditional_t<TColorOrder == ColorOrder::GBR, DotStarGbrFeature, DotStarGrbFeature>>>>;
    };

    template <ColorOrder TColorOrder>
    struct Lpd8806FeatureSelector
    {
        static_assert(
            TColorOrder == ColorOrder::GRB || TColorOrder == ColorOrder::BRG,
            "LPD8806 only supports GRB and BRG.");

        using Type = std::conditional_t<TColorOrder == ColorOrder::BRG, Lpd8806BrgFeature, Lpd8806GrbFeature>;
    };

    template <ColorOrder TColorOrder>
    struct Lpd6803FeatureSelector
    {
        static_assert(
            TColorOrder == ColorOrder::RGB || TColorOrder == ColorOrder::GRB ||
                TColorOrder == ColorOrder::GBR || TColorOrder == ColorOrder::BRG,
            "LPD6803 supports RGB, GRB, GBR, and BRG.");

        using Type = std::conditional_t<
            TColorOrder == ColorOrder::RGB,
            Lpd6803RgbFeature,
            std::conditional_t<
                TColorOrder == ColorOrder::GBR,
                Lpd6803GbrFeature,
                std::conditional_t<TColorOrder == ColorOrder::BRG, Lpd6803BrgFeature, Lpd6803GrbFeature>>>;
    };

    template <ColorOrder TColorOrder>
    struct Tm1814FeatureSelector
    {
        static_assert(TColorOrder == ColorOrder::WRGB, "TM1814 RGBW order is fixed to WRGB.");
        using Type = NeoWrgbTm1814Feature;
    };

    template <ColorOrder TColorOrder>
    struct Tm1829FeatureSelector
    {
        static_assert(TColorOrder == ColorOrder::BRG, "TM1829 RGB order is fixed to BRG.");
        using Type = NeoBrgFeature;
    };

    template <ColorOrder TColorOrder>
    struct Ucs8903FeatureSelector
    {
        static_assert(TColorOrder == ColorOrder::RGB, "UCS8903 order is fixed to RGB.");
        using Type = NeoRgbUcs8903Feature;
    };

    template <ColorOrder TColorOrder>
    struct Ucs8904FeatureSelector
    {
        static_assert(TColorOrder == ColorOrder::RGBW, "UCS8904 order is fixed to RGBW.");
        using Type = NeoRgbwUcs8904Feature;
    };

    template <ColorOrder TColorOrder>
    struct P9813FeatureSelector
    {
        static_assert(TColorOrder == ColorOrder::BGR, "P9813 order is fixed to BGR.");
        using Type = std::conditional_t<TColorOrder == ColorOrder::BGR, P9813BgrFeature, P9813BgrFeature>;
    };

    template <bool TRgbw, ColorOrder TColorOrder>
    struct Ws2812xFeatureSelector
    {
        static constexpr bool IsRgbOrder =
            TColorOrder == ColorOrder::GRB || TColorOrder == ColorOrder::RGB ||
            TColorOrder == ColorOrder::BRG || TColorOrder == ColorOrder::RBG ||
            TColorOrder == ColorOrder::BGR || TColorOrder == ColorOrder::GBR;

        static constexpr bool IsRgbwOrder =
            TColorOrder == ColorOrder::GRBW || TColorOrder == ColorOrder::RGBW ||
            TColorOrder == ColorOrder::BRGW || TColorOrder == ColorOrder::RBGW ||
            TColorOrder == ColorOrder::BGRW || TColorOrder == ColorOrder::GBRW ||
            TColorOrder == ColorOrder::WRGB;

        static_assert(
            TRgbw ? IsRgbwOrder : IsRgbOrder,
            "WS2812x color order does not match TRgbw (RGB vs RGBW).");

        using Type = std::conditional_t<
            TRgbw,
            std::conditional_t<
                TColorOrder == ColorOrder::RGBW,
                NeoRgbwFeature,
                std::conditional_t<
                    TColorOrder == ColorOrder::BRGW,
                    NeoBrgwFeature,
                    std::conditional_t<
                        TColorOrder == ColorOrder::RBGW,
                        NeoRbgwFeature,
                        std::conditional_t<
                            TColorOrder == ColorOrder::BGRW,
                            NeoBgrwFeature,
                            std::conditional_t<
                                TColorOrder == ColorOrder::GBRW,
                                NeoGbrwFeature,
                                std::conditional_t<TColorOrder == ColorOrder::WRGB, NeoWrgbFeature, NeoGrbwFeature>>>>>>,
            std::conditional_t<
                TColorOrder == ColorOrder::RGB,
                NeoRgbFeature,
                std::conditional_t<
                    TColorOrder == ColorOrder::BRG,
                    NeoBrgFeature,
                    std::conditional_t<
                        TColorOrder == ColorOrder::RBG,
                        NeoRbgFeature,
                        std::conditional_t<
                            TColorOrder == ColorOrder::BGR,
                            NeoBgrFeature,
                            std::conditional_t<TColorOrder == ColorOrder::GBR, NeoGbrFeature, NeoGrbFeature>>>>>>;
    };

    template <uint16_t TSpeedKbps>
    struct Ws2812xMethodSelector
    {
        static_assert(
            TSpeedKbps == 400 || TSpeedKbps == 800,
            "Ws2812x only supports 400 or 800 Kbps.");

        template <bool TInvertedOutput>
        using Type = std::conditional_t<
            TInvertedOutput,
            std::conditional_t<TSpeedKbps == 400, Rp2040x4N400KbpsInvertedMethod, Rp2040x4NWs2812xInvertedMethod>,
            std::conditional_t<TSpeedKbps == 400, Rp2040x4N400KbpsMethod, Rp2040x4NWs2812xMethod>>;
    };

    template <bool TRgbw,
              uint16_t TSpeedKbps,
              bool TInvertedOutput,
              ColorOrder TColorOrder>
    using Ws2812x = NeoPixelBus<typename Ws2812xFeatureSelector<TRgbw, TColorOrder>::Type,
                                typename Ws2812xMethodSelector<TSpeedKbps>::template Type<TInvertedOutput>>;
    /// TM1814 — 4-channel RGBW (inverted signal)
    template <bool TInvertedOutput,
              ColorOrder TColorOrder>
    using Tm1814 = NeoPixelBus<typename Tm1814FeatureSelector<TColorOrder>::Type,
                               std::conditional_t<TInvertedOutput, Rp2040x4NTm1814InvertedMethod, Rp2040x4NTm1814Method>>;
    /// TM1829 — 3-channel RGB (inverted signal)
    template <bool TInvertedOutput,
              ColorOrder TColorOrder>
    using Tm1829 = NeoPixelBus<typename Tm1829FeatureSelector<TColorOrder>::Type,
                               std::conditional_t<TInvertedOutput, Rp2040x4NTm1829InvertedMethod, Rp2040x4NTm1829Method>>;
    /// UCS8903 — 3-channel RGB (48-bit colour)
    template <bool TInvertedOutput,
              ColorOrder TColorOrder>
    using Ucs8903 = NeoPixelBus<typename Ucs8903FeatureSelector<TColorOrder>::Type,
                                std::conditional_t<TInvertedOutput, Rp2040x4NWs2812xInvertedMethod, Rp2040x4NWs2812xMethod>>;
    /// UCS8904 — 4-channel RGBW (64-bit colour)
    template <bool TInvertedOutput,
              ColorOrder TColorOrder>
    using Ucs8904 = NeoPixelBus<typename Ucs8904FeatureSelector<TColorOrder>::Type,
                                std::conditional_t<TInvertedOutput, Rp2040x4NWs2812xInvertedMethod, Rp2040x4NWs2812xMethod>>;

    // =========================================================================
    // Two-wire buses — hardware SPI
    // =========================================================================

    /// APA102 / DotStar — 3-channel RGB
    template <ColorOrder TColorOrder>
    using DotStar = NeoPixelBus<typename DotStarFeatureSelector<TColorOrder>::Type,
                                DotStarSpiHzMethod>;
    /// LPD8806 — 3-channel RGB
    template <ColorOrder TColorOrder>
    using Lpd8806 = NeoPixelBus<typename Lpd8806FeatureSelector<TColorOrder>::Type,
                                Lpd8806SpiHzMethod>;
    /// LPD6803 — 3-channel RGB
    template <ColorOrder TColorOrder>
    using Lpd6803 = NeoPixelBus<typename Lpd6803FeatureSelector<TColorOrder>::Type,
                                Lpd6803SpiHzMethod>;
    /// WS2801 — 3-channel RGB
    template <ColorOrder TColorOrder>
    using Ws2801 = NeoPixelBus<typename RgbFeatureSelector<TColorOrder>::Type,
                               Ws2801SpiHzMethod>;
    /// P9813 — 3-channel RGB
    template <ColorOrder TColorOrder>
    using P9813 = NeoPixelBus<typename P9813FeatureSelector<TColorOrder>::Type,
                              P9813SpiHzMethod>;

} // namespace PicoLED