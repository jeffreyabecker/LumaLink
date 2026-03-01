#include "rendering/PioMonoTxEngine.h"

#include "hardware/clocks.h"

namespace PicoLED
{

    PioMonoTxEngine::ProgramRef PioMonoTxEngine::sProgramRefs_[PioMonoTxEngine::MaxProgramRefs] = {};

    PioMonoTxEngine::~PioMonoTxEngine()
    {
        cleanup();
    }

    bool PioMonoTxEngine::begin(
        uint8_t pioUnit,
        uint8_t pin,
        bool invertedOutput,
        float bitRateHz,
        uint fifoWordBits,
        const pio_program* program,
        uint8_t bitCycles,
        pio_sm_config (*getDefaultConfig)(uint offset))
    {
        cleanup();

        if (pioUnit >= NUM_PIOS)
        {
            return false;
        }

    #if NUM_PIOS == 2
        pioInstance_ = (pioUnit == 0) ? pio0 : pio1;
    #elif NUM_PIOS == 3
        pioInstance_ = (pioUnit == 0) ? pio0 : (pioUnit == 1 ? pio1 : pio2);
    #endif
        irqIndex_ = (pioUnit == 0) ? 0 : 1;
        pin_ = pin;
        program_ = program;

        mergedFifoCount_ = static_cast<uint8_t>((pioInstance_->dbg_cfginfo & PIO_DBG_CFGINFO_FIFO_DEPTH_BITS) * 2);

        int slot = findProgramRef(pioInstance_, program_);
        if (slot < 0)
        {
            slot = findFreeProgramRefSlot();
            if (slot < 0)
            {
                cleanup();
                return false;
            }

            const int existingOffset = findProgramOffsetInPio(pioInstance_, program_);
            if (existingOffset >= 0)
            {
                sProgramRefs_[slot] = ProgramRef{
                    .pio = pioInstance_,
                    .program = program_,
                    .offset = static_cast<uint>(existingOffset),
                    .refCount = 1,
                    .ownsAllocation = false,
                };
                programOffset_ = static_cast<uint>(existingOffset);
            }
            else
            {
                if (!pio_can_add_program(pioInstance_, program_))
                {
                    cleanup();
                    return false;
                }

                const uint offset = pio_add_program(pioInstance_, program_);
                sProgramRefs_[slot] = ProgramRef{
                    .pio = pioInstance_,
                    .program = program_,
                    .offset = offset,
                    .refCount = 1,
                    .ownsAllocation = true,
                };
                programOffset_ = offset;
            }
        }
        else
        {
            sProgramRefs_[slot].refCount++;
            programOffset_ = sProgramRefs_[slot].offset;
        }

        sm_ = pio_claim_unused_sm(pioInstance_, true);

        const float div = clock_get_hz(clk_sys) / (bitRateHz * bitCycles);
        pio_sm_config smConfig = getDefaultConfig(programOffset_);
        sm_config_set_sideset_pins(&smConfig, pin_);
        sm_config_set_out_shift(&smConfig, false, true, fifoWordBits);
        sm_config_set_fifo_join(&smConfig, PIO_FIFO_JOIN_TX);
        sm_config_set_clkdiv(&smConfig, div);

        pio_gpio_init(pioInstance_, pin_);
        pio_sm_set_consecutive_pindirs(pioInstance_, sm_, pin_, 1, true);
        pio_sm_init(pioInstance_, sm_, programOffset_, &smConfig);
        pio_sm_set_enabled(pioInstance_, sm_, true);

        if (invertedOutput)
        {
            gpio_set_outover(pin_, GPIO_OVERRIDE_INVERT);
        }

        return true;
    }

    void PioMonoTxEngine::cleanup()
    {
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

        if (pioInstance_ != nullptr && program_ != nullptr)
        {
            const int slot = findProgramRef(pioInstance_, program_);
            if (slot >= 0)
            {
                if (sProgramRefs_[slot].refCount > 0)
                {
                    sProgramRefs_[slot].refCount--;
                }

                if (sProgramRefs_[slot].refCount == 0)
                {
                    if (sProgramRefs_[slot].ownsAllocation)
                    {
                        pio_remove_program(
                            sProgramRefs_[slot].pio,
                            sProgramRefs_[slot].program,
                            sProgramRefs_[slot].offset);
                    }
                    sProgramRefs_[slot] = {};
                }
            }
        }

        pioInstance_ = nullptr;
        irqIndex_ = 0;
        pin_ = 0;
        mergedFifoCount_ = 0;
        program_ = nullptr;
        programOffset_ = 0;
    }

    int PioMonoTxEngine::findProgramRef(PIO pio, const pio_program* program)
    {
        for (size_t i = 0; i < MaxProgramRefs; ++i)
        {
            if (sProgramRefs_[i].refCount == 0)
            {
                continue;
            }

            if (sProgramRefs_[i].pio == pio && sProgramRefs_[i].program == program)
            {
                return static_cast<int>(i);
            }
        }

        return -1;
    }

    int PioMonoTxEngine::findFreeProgramRefSlot()
    {
        for (size_t i = 0; i < MaxProgramRefs; ++i)
        {
            if (sProgramRefs_[i].refCount == 0)
            {
                return static_cast<int>(i);
            }
        }

        return -1;
    }

    int PioMonoTxEngine::findProgramOffsetInPio(PIO pio, const pio_program* program)
    {
        if (pio == nullptr || program == nullptr || program->instructions == nullptr)
        {
            return -1;
        }

        if (program->length == 0 || program->length > PIO_INSTRUCTION_COUNT)
        {
            return -1;
        }

        const uint maxStart = PIO_INSTRUCTION_COUNT - program->length;
        for (uint start = 0; start <= maxStart; ++start)
        {
            bool matches = true;
            for (uint i = 0; i < program->length; ++i)
            {
                if (pio->instr_mem[start + i] != program->instructions[i])
                {
                    matches = false;
                    break;
                }
            }

            if (matches)
            {
                return static_cast<int>(start);
            }
        }

        return -1;
    }

} // namespace PicoLED
