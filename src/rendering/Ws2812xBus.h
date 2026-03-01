#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <vector>

#include "rendering/Bus.h"
#include "rendering/DmaPioTxEngine.h"
#include "rendering/PioMonoTxEngine.h"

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
    [[nodiscard]] ColorOrder colorOrder() const { return colorOrder_; }

private:
    void packPixelsToDmaBuffer();

    uint8_t pin_ = 16;
    uint8_t pioUnit_ = 0;
    uint16_t frequencyKHz_ = 800;
    ColorOrder colorOrder_ = ColorOrder::GRB;

    uint8_t mergedFifoCount_ = 0;
    uint32_t fifoCacheEmptyDeltaUs_ = 0;

    uint fifoWordBits_ = 8;
    dma_channel_transfer_size dmaTransferSize_ = DMA_SIZE_8;
    uint dmaTransferCount_ = 0;

    std::vector<uint8_t> dmaData_;
    PioMonoTxEngine pioEngine_;
    DmaPioTxEngine txEngine_;

    static constexpr uint32_t ResetTimeUs = 300;
};

} // namespace PicoLED
