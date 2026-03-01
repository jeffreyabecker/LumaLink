#pragma once

#include <Arduino.h>

#include "hardware/pio.h"

namespace PicoLED
{

class PioMonoTxEngine
{
public:
    PioMonoTxEngine() = default;
    ~PioMonoTxEngine();

    PioMonoTxEngine(const PioMonoTxEngine&) = delete;
    PioMonoTxEngine& operator=(const PioMonoTxEngine&) = delete;

    bool begin(
        uint8_t pioUnit,
        uint8_t pin,
        bool invertedOutput,
        float bitRateHz,
        uint fifoWordBits,
        const pio_program* program,
        uint8_t bitCycles,
        pio_sm_config (*getDefaultConfig)(uint offset));

    void cleanup();

    [[nodiscard]] PIO pioInstance() const { return pioInstance_; }
    [[nodiscard]] int sm() const { return sm_; }
    [[nodiscard]] uint8_t irqIndex() const { return irqIndex_; }
    [[nodiscard]] uint8_t mergedFifoCount() const { return mergedFifoCount_; }

private:
    struct ProgramRef
    {
        PIO pio = nullptr;
        const pio_program* program = nullptr;
        uint offset = 0;
        uint16_t refCount = 0;
        bool ownsAllocation = false;
    };

    static constexpr size_t MaxProgramRefs = 8;

    static int findProgramRef(PIO pio, const pio_program* program);
    static int findFreeProgramRefSlot();
    static int findProgramOffsetInPio(PIO pio, const pio_program* program);

    PIO pioInstance_ = nullptr;
    int sm_ = -1;
    uint8_t irqIndex_ = 0;
    uint8_t pin_ = 0;
    uint8_t mergedFifoCount_ = 0;

    const pio_program* program_ = nullptr;
    uint programOffset_ = 0;

    static ProgramRef sProgramRefs_[MaxProgramRefs];
};

} // namespace PicoLED
