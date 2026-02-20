#include "rendering/Ws2812xBus.h"

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pio.h"

namespace PicoLED
{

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
            return (pioUnit == 0) ? pio0 : pio1;
        }

        inline uint8_t resolveIrqIndex(uint8_t pioUnit)
        {
            return (pioUnit == 0) ? 0 : 1;
        }
    } // namespace

    Ws2812xBus* Ws2812xBus::sDmaOwnerByChannel_[NUM_DMA_CHANNELS] = {
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    };

    int32_t Ws2812xBus::sIrqRefCount_[2] = {0, 0};
    uint Ws2812xBus::sProgramOffsetByPio_[2] = {ProgramNotLoaded, ProgramNotLoaded};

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

        const auto len = static_cast<uint16_t>(config_.getParameterValue<ParamUInt16>(BusParam::Length, 1u));
        if (len == 0)
        {
            return;
        }

        Bus::begin();

        pioInstance_ = resolvePioInstance(pioUnit_);
        irqIndex_ = resolveIrqIndex(pioUnit_);

        const size_t bytesPerPixel = 3;
        const size_t sizeData = static_cast<size_t>(length_) * bytesPerPixel;

        dmaData_.assign(sizeData, 0);

        mergedFifoCount_ = static_cast<uint8_t>((pioInstance_->dbg_cfginfo & PIO_DBG_CFGINFO_FIFO_DEPTH_BITS) * 2);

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
        const float bitLengthUs = 1000000.0f / bitRateHz;
        fifoCacheEmptyDeltaUs_ = static_cast<uint32_t>(bitLengthUs * fifoWordBits_ * (mergedFifoCount_ + 1));

        const uint pioIndex = (pioInstance_ == pio0) ? 0u : 1u;
        if (sProgramOffsetByPio_[pioIndex] == ProgramNotLoaded)
        {
            if (!pio_can_add_program(pioInstance_, &Ws2812xPioProgram))
            {
                cleanup();
                return;
            }
            sProgramOffsetByPio_[pioIndex] = pio_add_program(pioInstance_, &Ws2812xPioProgram);
        }

        const uint offset = sProgramOffsetByPio_[pioIndex];

        sm_ = pio_claim_unused_sm(pioInstance_, true);

        const float div = clock_get_hz(clk_sys) / (bitRateHz * Ws2812xBitCycles);
        pio_sm_config smConfig = getDefaultWs2812xSmConfig(offset);
        sm_config_set_sideset_pins(&smConfig, pin_);
        sm_config_set_out_shift(&smConfig, false, true, fifoWordBits_);
        sm_config_set_fifo_join(&smConfig, PIO_FIFO_JOIN_TX);
        sm_config_set_clkdiv(&smConfig, div);

        pio_gpio_init(pioInstance_, pin_);
        pio_sm_set_consecutive_pindirs(pioInstance_, sm_, pin_, 1, true);
        pio_sm_init(pioInstance_, sm_, offset, &smConfig);
        pio_sm_set_enabled(pioInstance_, sm_, true);

        if (invertedOutput_)
        {
            gpio_set_outover(pin_, GPIO_OVERRIDE_INVERT);
        }

        dmaChannel_ = dma_claim_unused_channel(true);

        if (sDmaOwnerByChannel_[dmaChannel_] == nullptr)
        {
            sDmaOwnerByChannel_[dmaChannel_] = this;
        }

        if (sIrqRefCount_[irqIndex_]++ == 0)
        {
            irq_add_shared_handler(
                (irqIndex_ == 0) ? DMA_IRQ_0 : DMA_IRQ_1,
                (irqIndex_ == 0) ? dmaIrqHandler0 : dmaIrqHandler1,
                PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
            irq_set_enabled((irqIndex_ == 0) ? DMA_IRQ_0 : DMA_IRQ_1, true);
        }

        dma_channel_config dmaConfig = dma_channel_get_default_config(dmaChannel_);
        channel_config_set_transfer_data_size(&dmaConfig, dmaTransferSize_);
        channel_config_set_read_increment(&dmaConfig, true);
        channel_config_set_write_increment(&dmaConfig, false);
        channel_config_set_bswap(&dmaConfig, true);
        channel_config_set_dreq(&dmaConfig, pio_get_dreq(pioInstance_, sm_, true));

        dma_channel_configure(
            dmaChannel_,
            &dmaConfig,
            &(pioInstance_->txf[sm_]),
            dmaData_.data(),
            dmaTransferCount_,
            false);

        dma_irqn_set_channel_enabled(irqIndex_, dmaChannel_, true);
        txState_ = TxState::FifoEmptied;
    }

    void Ws2812xBus::show()
    {
        if (!valid_ || sm_ < 0 || dmaChannel_ < 0)
        {
            return;
        }

        while (!isReadyToSend())
        {
            yield();
        }

        packPixelsToDmaBuffer();

        txState_ = TxState::Sending;

        dma_channel_set_read_addr(dmaChannel_, dmaData_.data(), false);
        dma_channel_start(dmaChannel_);
    }

    void Ws2812xBus::cleanup()
    {
        if (dmaChannel_ >= 0)
        {
            while (!isReadyToSend())
            {
                yield();
            }

            dma_irqn_set_channel_enabled(irqIndex_, dmaChannel_, false);

            if (sDmaOwnerByChannel_[dmaChannel_] == this)
            {
                sDmaOwnerByChannel_[dmaChannel_] = nullptr;
            }

            if (--sIrqRefCount_[irqIndex_] == 0)
            {
                irq_set_enabled((irqIndex_ == 0) ? DMA_IRQ_0 : DMA_IRQ_1, false);
                irq_remove_handler(
                    (irqIndex_ == 0) ? DMA_IRQ_0 : DMA_IRQ_1,
                    (irqIndex_ == 0) ? dmaIrqHandler0 : dmaIrqHandler1);
            }

            dma_channel_unclaim(dmaChannel_);
            dmaChannel_ = -1;
        }

        if (sm_ >= 0 && pioInstance_ != nullptr)
        {
            pio_sm_clear_fifos(pioInstance_, sm_);
            pio_sm_set_enabled(pioInstance_, sm_, false);
            pio_sm_unclaim(pioInstance_, sm_);
            sm_ = -1;
        }

        if (pin_ <= 29)
        {
            pinMode(pin_, INPUT);
        }

        txState_ = TxState::FifoEmptied;
        dmaCompletedAtUs_ = 0;

        dmaData_.clear();

        pioInstance_ = nullptr;
        pioUnit_ = 0;
        irqIndex_ = 0;

        Bus::cleanup();
    }

    void Ws2812xBus::packPixelsToDmaBuffer()
    {
        const size_t bytesPerPixel = 3;
        if (dmaData_.size() != static_cast<size_t>(length_) * bytesPerPixel)
        {
            return;
        }

        size_t outIndex = 0;
        for (uint16_t i = 0; i < length_; ++i)
        {
            const Color& color = pixels_[i];
            dmaData_[outIndex++] = color.g;
            dmaData_[outIndex++] = color.r;
            dmaData_[outIndex++] = color.b;
        }
    }

    bool Ws2812xBus::isReadyToSend() const
    {
        switch (txState_)
        {
        case TxState::Sending:
            return false;

        case TxState::DmaCompleted:
        {
            const uint32_t elapsedUs = micros() - dmaCompletedAtUs_;
            const uint32_t requiredUs = ResetTimeUs + fifoCacheEmptyDeltaUs_;
            if (elapsedUs >= requiredUs)
            {
                txState_ = TxState::FifoEmptied;
                return true;
            }
            return false;
        }

        case TxState::FifoEmptied:
        default:
            return true;
        }
    }

    void Ws2812xBus::dmaIrqHandler0()
    {
        handleDmaIrq(0);
    }

    void Ws2812xBus::dmaIrqHandler1()
    {
        handleDmaIrq(1);
    }

    void Ws2812xBus::handleDmaIrq(uint8_t irqIndex)
    {
        for (uint dmaChannel = 0; dmaChannel < NUM_DMA_CHANNELS; ++dmaChannel)
        {
            Ws2812xBus* owner = sDmaOwnerByChannel_[dmaChannel];
            if (owner == nullptr)
            {
                continue;
            }

            if (!dma_irqn_get_channel_status(irqIndex, dmaChannel))
            {
                continue;
            }

            dma_irqn_acknowledge_channel(irqIndex, dmaChannel);

            if (owner->irqIndex_ == irqIndex)
            {
                owner->onDmaFinished();
            }
        }
    }

    void Ws2812xBus::onDmaFinished()
    {
        dmaCompletedAtUs_ = micros();
        txState_ = TxState::DmaCompleted;
    }

} // namespace PicoLED
