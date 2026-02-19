#pragma once

#include <Arduino.h>

#include <array>
#include <cstddef>
#include <Util.h>

namespace PicoLED
{

    enum class HardwareInterfaceKind : uint8_t
    {
        Gpio,
        PioStateMachine,
        DmaChannel,
        AdcInput,
        PwmSlice,
        I2cBus,
        SpiBus,
        UartPort,
    };

    struct HardwareInterfaceRange
    {
        HardwareInterfaceKind kind;
        uint8_t firstIndex;
        uint8_t count;
        const char *namePrefix;
    };

#ifndef PICOLED_PLATFORM_GPIO_COUNT
#define PICOLED_PLATFORM_GPIO_COUNT (30)
#endif
    static constexpr uint8_t PlatformGpioCount = PICOLED_PLATFORM_GPIO_COUNT;

#ifndef PICOLED_PLATFORM_PIO_SM_COUNT
#define PICOLED_PLATFORM_PIO_SM_COUNT (8)
#endif
    static constexpr uint8_t PlatformPioStateMachineCount = PICOLED_PLATFORM_PIO_SM_COUNT;

#ifndef PICOLED_PLATFORM_DMA_COUNT
#define PICOLED_PLATFORM_DMA_COUNT (12)
#endif
    static constexpr uint8_t PlatformDmaChannelCount = PICOLED_PLATFORM_DMA_COUNT;

#ifndef PICOLED_PLATFORM_ADC_INPUT_COUNT
#define PICOLED_PLATFORM_ADC_INPUT_COUNT (4)
#endif
    static constexpr uint8_t PlatformAdcInputCount = PICOLED_PLATFORM_ADC_INPUT_COUNT;

#ifndef PICOLED_PLATFORM_PWM_SLICE_COUNT
#define PICOLED_PLATFORM_PWM_SLICE_COUNT (12)
#endif
    static constexpr uint8_t PlatformPwmSliceCount = PICOLED_PLATFORM_PWM_SLICE_COUNT;

#ifndef PICOLED_PLATFORM_I2C_BUS_COUNT
#define PICOLED_PLATFORM_I2C_BUS_COUNT (2)
#endif
    static constexpr uint8_t PlatformI2cBusCount = PICOLED_PLATFORM_I2C_BUS_COUNT;

#ifndef PICOLED_PLATFORM_SPI_BUS_COUNT
#define PICOLED_PLATFORM_SPI_BUS_COUNT (2)
#endif
    static constexpr uint8_t PlatformSpiBusCount = PICOLED_PLATFORM_SPI_BUS_COUNT;

#ifndef PICOLED_PLATFORM_UART_PORT_COUNT
#define PICOLED_PLATFORM_UART_PORT_COUNT (2)
#endif
    static constexpr uint8_t PlatformUartPortCount = PICOLED_PLATFORM_UART_PORT_COUNT;

#ifndef PICOLED_PLATFORM_RESOURCE_TYPE_CAPACITY
#define PICOLED_PLATFORM_RESOURCE_TYPE_CAPACITY (16)
#endif
    static constexpr size_t PlatformResourceTypeCapacity = PICOLED_PLATFORM_RESOURCE_TYPE_CAPACITY;

#ifndef PICOLED_PLATFORM_RESOURCE_CAPACITY
#define PICOLED_PLATFORM_RESOURCE_CAPACITY (32)
#endif
    static constexpr size_t PlatformResourceCapacity = PICOLED_PLATFORM_RESOURCE_CAPACITY;

    static constexpr std::array<HardwareInterfaceRange, 8> PlatformHardwareInterfaceRanges = {
        HardwareInterfaceRange{ HardwareInterfaceKind::Gpio, 0, PlatformGpioCount, "gpio" },
        HardwareInterfaceRange{ HardwareInterfaceKind::PioStateMachine, 0, PlatformPioStateMachineCount, "pio_sm" },
        HardwareInterfaceRange{ HardwareInterfaceKind::DmaChannel, 0, PlatformDmaChannelCount, "dma" },
        HardwareInterfaceRange{ HardwareInterfaceKind::AdcInput, 0, PlatformAdcInputCount, "adc" },
        HardwareInterfaceRange{ HardwareInterfaceKind::PwmSlice, 0, PlatformPwmSliceCount, "pwm" },
        HardwareInterfaceRange{ HardwareInterfaceKind::I2cBus, 0, PlatformI2cBusCount, "i2c" },
        HardwareInterfaceRange{ HardwareInterfaceKind::SpiBus, 0, PlatformSpiBusCount, "spi" },
        HardwareInterfaceRange{ HardwareInterfaceKind::UartPort, 0, PlatformUartPortCount, "uart" },
    };

    constexpr size_t platformInterfaceCapacity()
    {
        size_t total = 0;
        for (const HardwareInterfaceRange &range : PlatformHardwareInterfaceRanges)
        {
            total += range.count;
        }

        return total;
    }

    static constexpr size_t PlatformInterfaceCapacity = platformInterfaceCapacity();

} // namespace PicoLED
