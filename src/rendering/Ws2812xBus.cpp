#include "rendering/Ws2812xBus.h"

#include "hardware/dma.h"
#include "hardware/pio.h"

namespace PicoLED
{

    static constexpr uint8_t Ws2812xBitDepthPerChannel = 8;

    namespace
    {
        static const uint16_t Ws2812xPioInstructions[] = {
            0x6021,
            0x1023,
            0x1000,
            0xa042,
        };

        static const pio_program Ws2812xPioProgram = {
            .instructions = Ws2812xPioInstructions,
            .length = 4,
            .origin = -1,
            .pio_version = 0,
            .used_gpio_ranges = 0,
        };

        constexpr uint8_t Ws2812xBitCycles = 3;

        inline pio_sm_config getDefaultWs2812xSmConfig(uint offset)
        {
            pio_sm_config config = pio_get_default_sm_config();
            sm_config_set_wrap(&config, offset, offset + 3);
            sm_config_set_sideset(&config, 1, false, false);
            return config;
        }

        inline PIO resolvePioInstance(uint8_t pioUnit)
        {
#if NUM_PIOS == 2
            return (pioUnit == 0) ? pio0 : pio1;
#elif NUM_PIOS == 3
            return (pioUnit == 0) ? pio0 : (pioUnit == 1 ? pio1 : pio2);
#endif
        }

        inline uint8_t resolveIrqIndex(uint8_t pioUnit)
        {
            return (pioUnit == 0) ? 0 : 1;
        }
    } // namespace

    Ws2812xBus::Ws2812xBus(BusConfig config, ColorTransform transform)
        : Bus(std::move(config), std::move(transform))
    {
    }

    Ws2812xBus::~Ws2812xBus()
    {
        cleanup();
    }

    void Ws2812xBus::begin()
    {
        cleanup();

        pin_ = config_.getParameterValue<ParamPinNumber>(BusParam::Pin, static_cast<ParamPinNumber>(16));
        pioUnit_ = config_.getParameterValue<ParamUInt8>(BusParam::PioUnit, static_cast<ParamUInt8>(0));
        frequencyKHz_ = config_.getParameterValue<ParamUInt16>(BusParam::FrequencyKHz, static_cast<ParamUInt16>(800));
        const ParamString colorOrderValue = config_.getParameterValue<ParamString>(
            BusParam::ColorOrder,
            ParamString(colorOrderName(ColorOrder::GRB)));
        colorOrder_ = parseColorOrder(colorOrderValue.c_str(), ColorOrder::GRB);

        if (pioUnit_ >= NUM_PIOS)
        {
            return;
        }

    
        if (length_ == 0)
        {
            return;
        }

        Bus::begin();

        const PIO pioInstance = resolvePioInstance(pioUnit_);
        const uint8_t irqIndex = resolveIrqIndex(pioUnit_);

        const size_t bytesPerPixel = Color::packedSizeForBitDepth<Ws2812xBitDepthPerChannel>(colorOrder_);
        const size_t sizeData = static_cast<size_t>(length_) * bytesPerPixel;

        dmaData_.assign(sizeData, 0);

        fifoWordBits_ = 8;
        if ((sizeData % 4u) == 0u)
        {
            fifoWordBits_ = 32;
        }
        else if ((sizeData % 2u) == 0u)
        {
            fifoWordBits_ = 16;
        }

        dmaTransferSize_ = static_cast<dma_channel_transfer_size>(fifoWordBits_ / 16);
        dmaTransferCount_ = static_cast<uint>(sizeData / (fifoWordBits_ / 8));

        const float bitRateHz = static_cast<float>(frequencyKHz_) * 1000.0f;

        if (!pioEngine_.begin(
                pioUnit_,
                pin_,
                invertedOutput_,
                bitRateHz,
                fifoWordBits_,
                &Ws2812xPioProgram,
                Ws2812xBitCycles,
                getDefaultWs2812xSmConfig))
        {
            cleanup();
            return;
        }

        mergedFifoCount_ = pioEngine_.mergedFifoCount();

        const float bitLengthUs = 1000000.0f / bitRateHz;
        fifoCacheEmptyDeltaUs_ = static_cast<uint32_t>(bitLengthUs * fifoWordBits_ * (mergedFifoCount_ + 1));

        txEngine_.begin(
            pioInstance,
            pioEngine_.sm(),
            irqIndex,
            dmaTransferSize_,
            dmaTransferCount_,
            dmaData_.data());
    }

    void Ws2812xBus::show()
    {
        if (!valid_ || pioEngine_.sm() < 0)
        {
            return;
        }

        const uint32_t quietTimeUs = ResetTimeUs + fifoCacheEmptyDeltaUs_;
        while (!txEngine_.isReadyToSend(quietTimeUs))
        {
            yield();
        }

        packPixelsToDmaBuffer();

        txEngine_.startSend(dmaData_.data());
    }

    void Ws2812xBus::cleanup()
    {
        const uint32_t quietTimeUs = ResetTimeUs + fifoCacheEmptyDeltaUs_;
        while (!txEngine_.isReadyToSend(quietTimeUs))
        {
            yield();
        }

        txEngine_.cleanup();

        pioEngine_.cleanup();

        dmaData_.clear();

        Bus::cleanup();
    }

    void Ws2812xBus::packPixelsToDmaBuffer()
    {
        const size_t bytesPerPixel = Color::packedSizeForBitDepth<Ws2812xBitDepthPerChannel>(colorOrder_);
        if (dmaData_.size() != static_cast<size_t>(length_) * bytesPerPixel)
        {
            return;
        }

        size_t outIndex = 0;
        for (uint16_t i = 0; i < length_; ++i)
        {
            const Color &color = pixels_[i];
            color.pack<Ws2812xBitDepthPerChannel>(
                std::span<uint8_t>(dmaData_.data() + outIndex, bytesPerPixel),
                colorOrder_);
            outIndex += bytesPerPixel;
        }
    }

} // namespace PicoLED
