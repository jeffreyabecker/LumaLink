#include "rendering/DmaPioTxEngine.h"

#include "hardware/irq.h"

namespace PicoLED
{

    DmaPioTxEngine* DmaPioTxEngine::sOwnerByChannel_[NUM_DMA_CHANNELS] = {
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    };

    int32_t DmaPioTxEngine::sIrqRefCount_[2] = {0, 0};

    DmaPioTxEngine::~DmaPioTxEngine()
    {
        cleanup();
    }

    bool DmaPioTxEngine::begin(
        PIO pioInstance,
        int sm,
        uint8_t irqIndex,
        dma_channel_transfer_size transferSize,
        uint transferCount,
        uint8_t* data)
    {
        cleanup();

        irqIndex_ = irqIndex;
        txState_ = TxState::FifoEmptied;

        dmaChannel_ = dma_claim_unused_channel(true);
        sOwnerByChannel_[dmaChannel_] = this;

        if (sIrqRefCount_[irqIndex_]++ == 0)
        {
            irq_add_shared_handler(
                (irqIndex_ == 0) ? DMA_IRQ_0 : DMA_IRQ_1,
                (irqIndex_ == 0) ? dmaIrqHandler0 : dmaIrqHandler1,
                PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
            irq_set_enabled((irqIndex_ == 0) ? DMA_IRQ_0 : DMA_IRQ_1, true);
        }

        dma_channel_config dmaConfig = dma_channel_get_default_config(dmaChannel_);
        channel_config_set_transfer_data_size(&dmaConfig, transferSize);
        channel_config_set_read_increment(&dmaConfig, true);
        channel_config_set_write_increment(&dmaConfig, false);
        channel_config_set_bswap(&dmaConfig, true);
        channel_config_set_dreq(&dmaConfig, pio_get_dreq(pioInstance, sm, true));

        dma_channel_configure(
            dmaChannel_,
            &dmaConfig,
            &(pioInstance->txf[sm]),
            data,
            transferCount,
            false);

        dma_irqn_set_channel_enabled(irqIndex_, dmaChannel_, true);
        return true;
    }

    void DmaPioTxEngine::cleanup()
    {
        if (dmaChannel_ < 0)
        {
            return;
        }

        dma_irqn_set_channel_enabled(irqIndex_, dmaChannel_, false);

        if (sOwnerByChannel_[dmaChannel_] == this)
        {
            sOwnerByChannel_[dmaChannel_] = nullptr;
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
        txState_ = TxState::FifoEmptied;
        dmaCompletedAtUs_ = 0;
        irqIndex_ = 0;
    }

    bool DmaPioTxEngine::isReadyToSend(uint32_t quietTimeUs) const
    {
        switch (txState_)
        {
        case TxState::Sending:
            return false;

        case TxState::DmaCompleted:
        {
            const uint32_t elapsedUs = micros() - dmaCompletedAtUs_;
            if (elapsedUs >= quietTimeUs)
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

    void DmaPioTxEngine::startSend(uint8_t* data)
    {
        if (dmaChannel_ < 0)
        {
            return;
        }

        txState_ = TxState::Sending;
        dma_channel_set_read_addr(dmaChannel_, data, false);
        dma_channel_start(dmaChannel_);
    }

    void DmaPioTxEngine::dmaIrqHandler0()
    {
        handleDmaIrq(0);
    }

    void DmaPioTxEngine::dmaIrqHandler1()
    {
        handleDmaIrq(1);
    }

    void DmaPioTxEngine::handleDmaIrq(uint8_t irqIndex)
    {
        for (uint dmaChannel = 0; dmaChannel < NUM_DMA_CHANNELS; ++dmaChannel)
        {
            DmaPioTxEngine* owner = sOwnerByChannel_[dmaChannel];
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

    void DmaPioTxEngine::onDmaFinished()
    {
        dmaCompletedAtUs_ = micros();
        txState_ = TxState::DmaCompleted;
    }

} // namespace PicoLED
