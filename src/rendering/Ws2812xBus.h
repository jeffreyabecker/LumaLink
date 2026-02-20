#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <vector>

#include "rendering/Bus.h"

namespace PicoLED
{

class Ws2812xBus : public Bus
{
public:
    explicit Ws2812xBus(BusConfig config, ColorTransform transform = nullptr);
    ~Ws2812xBus() override;

    void begin() override;
    void show() override;
    void cleanup() override;

    [[nodiscard]] uint8_t pin() const { return pin_; }
    [[nodiscard]] uint8_t pioUnit() const { return pioUnit_; }
    [[nodiscard]] uint16_t frequencyKHz() const { return frequencyKHz_; }

private:
    enum class TxState : uint8_t
    {
        FifoEmptied,
        Sending,
        DmaCompleted
    };

    void packPixelsToDmaBuffer();
    bool isReadyToSend() const;

    static void dmaIrqHandler0();
    static void dmaIrqHandler1();
    static void handleDmaIrq(uint8_t irqIndex);
    void onDmaFinished();

    uint8_t pin_ = 16;
    uint8_t pioUnit_ = 0;
    uint16_t frequencyKHz_ = 800;

    PIO pioInstance_ = nullptr;
    int sm_ = -1;
    int dmaChannel_ = -1;
    uint8_t irqIndex_ = 0;

    uint8_t mergedFifoCount_ = 0;
    uint32_t fifoCacheEmptyDeltaUs_ = 0;
    mutable TxState txState_ = TxState::FifoEmptied;
    volatile uint32_t dmaCompletedAtUs_ = 0;

    uint fifoWordBits_ = 8;
    dma_channel_transfer_size dmaTransferSize_ = DMA_SIZE_8;
    uint dmaTransferCount_ = 0;

    std::vector<uint8_t> dmaData_;

    static Ws2812xBus* sDmaOwnerByChannel_[NUM_DMA_CHANNELS];
    static int32_t sIrqRefCount_[2];
    static uint sProgramOffsetByPio_[2];
    static constexpr uint ProgramNotLoaded = static_cast<uint>(-1);

    static constexpr uint32_t ResetTimeUs = 300;
};

} // namespace PicoLED
