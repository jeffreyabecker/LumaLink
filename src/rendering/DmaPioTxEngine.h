#pragma once

#include <Arduino.h>

#include "hardware/dma.h"

namespace PicoLED
{

class DmaPioTxEngine
{
public:
    DmaPioTxEngine() = default;
    ~DmaPioTxEngine();

    DmaPioTxEngine(const DmaPioTxEngine&) = delete;
    DmaPioTxEngine& operator=(const DmaPioTxEngine&) = delete;

    bool begin(
        PIO pioInstance,
        int sm,
        uint8_t irqIndex,
        dma_channel_transfer_size transferSize,
        uint transferCount,
        uint8_t* data);

    void cleanup();

    [[nodiscard]] bool isReadyToSend(uint32_t quietTimeUs) const;

    void startSend(uint8_t* data);

private:
    enum class TxState : uint8_t
    {
        FifoEmptied,
        Sending,
        DmaCompleted
    };

    static void dmaIrqHandler0();
    static void dmaIrqHandler1();
    static void handleDmaIrq(uint8_t irqIndex);
    void onDmaFinished();

    int dmaChannel_ = -1;
    uint8_t irqIndex_ = 0;
    mutable TxState txState_ = TxState::FifoEmptied;
    volatile uint32_t dmaCompletedAtUs_ = 0;

    static DmaPioTxEngine* sOwnerByChannel_[NUM_DMA_CHANNELS];
    static int32_t sIrqRefCount_[2];
};

} // namespace PicoLED
