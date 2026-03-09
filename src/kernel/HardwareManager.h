#pragma once

#include <Arduino.h>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "kernel/ConfigurationManager.h"

namespace PicoLED
{

enum class HardwareResourceType : uint8_t
{
    GpioPin,
    PioUnit,
    PioStateMachine,
    DmaChannel,
    SpiBus,
    I2cBus,
    Uart,
    PwmSlice,
};

enum class HardwareOwner : uint8_t
{
    ConfigurationManager,
    HardwareManager,
    ModuleManager,
    PaletteManager,
    OutputManager,
    RenderPipeline,
    SerialAdapter,
    HttpAdapter,
    DdpAdapter,
    Cyw43WifiStack,
    ModuleInstance,
    OutputInstance,
    SystemComponent,
};

struct HardwareResourcePool
{
    HardwareResourceType type;
    uint16_t totalCount;
    bool individuallyAddressable;
};

struct HardwareAllocation
{
    HardwareResourceType type;
    uint16_t index;
    HardwareOwner owner;
    std::array<char, 32> ownerKey;
    std::array<char, 32> purpose;
};

struct HardwareClaimRequest
{
    HardwareResourceType type;
    uint16_t index;
    HardwareOwner owner;
    std::string_view ownerKey;
    std::string_view purpose;
};

#ifndef PICOLED_GPIO_PIN_COUNT
#define PICOLED_GPIO_PIN_COUNT 30
#endif
static constexpr uint16_t GpioPinCount = PICOLED_GPIO_PIN_COUNT;

#ifndef PICOLED_PIO_UNIT_COUNT
#define PICOLED_PIO_UNIT_COUNT 2
#endif
static constexpr uint16_t PioUnitCount = PICOLED_PIO_UNIT_COUNT;

#ifndef PICOLED_PIO_STATE_MACHINE_COUNT
#define PICOLED_PIO_STATE_MACHINE_COUNT 8
#endif
static constexpr uint16_t PioStateMachineCount = PICOLED_PIO_STATE_MACHINE_COUNT;

#ifndef PICOLED_DMA_CHANNEL_COUNT
#define PICOLED_DMA_CHANNEL_COUNT 12
#endif
static constexpr uint16_t DmaChannelCount = PICOLED_DMA_CHANNEL_COUNT;

#if defined(PICO_W) || defined(PICO2_W) || defined(WIFI_ENABLED)
#ifndef PICOLED_WIFI_RESERVED_PIO_UNIT
#define PICOLED_WIFI_RESERVED_PIO_UNIT 1
#endif
static constexpr uint16_t WifiReservedPioUnit = PICOLED_WIFI_RESERVED_PIO_UNIT;

#ifndef PICOLED_WIFI_RESERVED_DMA_CHANNEL_A
#define PICOLED_WIFI_RESERVED_DMA_CHANNEL_A 10
#endif
static constexpr uint16_t WifiReservedDmaChannelA = PICOLED_WIFI_RESERVED_DMA_CHANNEL_A;

#ifndef PICOLED_WIFI_RESERVED_DMA_CHANNEL_B
#define PICOLED_WIFI_RESERVED_DMA_CHANNEL_B 11
#endif
static constexpr uint16_t WifiReservedDmaChannelB = PICOLED_WIFI_RESERVED_DMA_CHANNEL_B;
#endif

#ifndef PICOLED_SPI_BUS_COUNT
#define PICOLED_SPI_BUS_COUNT 2
#endif
static constexpr uint16_t SpiBusCount = PICOLED_SPI_BUS_COUNT;

#ifndef PICOLED_I2C_BUS_COUNT
#define PICOLED_I2C_BUS_COUNT 2
#endif
static constexpr uint16_t I2cBusCount = PICOLED_I2C_BUS_COUNT;

#ifndef PICOLED_UART_COUNT
#define PICOLED_UART_COUNT 2
#endif
static constexpr uint16_t UartCount = PICOLED_UART_COUNT;

#ifndef PICOLED_PWM_SLICE_COUNT
#define PICOLED_PWM_SLICE_COUNT 8
#endif
static constexpr uint16_t PwmSliceCount = PICOLED_PWM_SLICE_COUNT;

class HardwareManager
{
  public:
    explicit HardwareManager(ConfigurationManager& configManager);
    bool begin();
    [[nodiscard]] bool ready() const;

    [[nodiscard]] std::span<const HardwareResourcePool> resourcePools() const;
    [[nodiscard]] std::span<const HardwareAllocation> allocations() const;
    [[nodiscard]] uint16_t totalCount(HardwareResourceType type) const;
    [[nodiscard]] uint16_t allocatedCount(HardwareResourceType type) const;
    [[nodiscard]] uint16_t availableCount(HardwareResourceType type) const;
    [[nodiscard]] std::size_t allocationCountFor(HardwareOwner owner, std::string_view ownerKey) const;
    [[nodiscard]] std::size_t allocationsFor(HardwareOwner owner, std::string_view ownerKey,
                                             std::span<HardwareAllocation> destination) const;
    [[nodiscard]] bool isAllocated(HardwareResourceType type, uint16_t index) const;
    [[nodiscard]] bool allocate(const HardwareClaimRequest& request);
    [[nodiscard]] bool release(HardwareResourceType type, uint16_t index, HardwareOwner owner,
                               std::string_view ownerKey);
    void releaseAll(HardwareOwner owner, std::string_view ownerKey);

  private:
    static constexpr std::size_t MaxResourcePools = 8;
    static constexpr std::size_t MaxAllocations = 64;

    void reservePlatformResources();
    [[nodiscard]] bool isOwnedBy(const HardwareAllocation& allocation, HardwareOwner owner,
                                 std::string_view ownerKey) const;
    [[nodiscard]] bool supports(HardwareResourceType type, uint16_t index) const;
    [[nodiscard]] int findAllocation(HardwareResourceType type, uint16_t index) const;
    static void copyLabel(std::array<char, 32>& destination, std::string_view source);

    ConfigurationManager& configManager_;
    bool initialized_ = false;
    std::array<HardwareResourcePool, MaxResourcePools> resourcePools_{};
    std::size_t resourcePoolCount_ = 0;
    std::array<HardwareAllocation, MaxAllocations> allocations_{};
    std::size_t allocationCount_ = 0;
};

} // namespace PicoLED
