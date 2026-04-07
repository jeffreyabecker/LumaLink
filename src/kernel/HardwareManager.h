#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "kernel/ConfigurationManager.h"

namespace LumaLink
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
    App,
    PaletteCatalogStore,
    RenderingManager,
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

#ifndef LUMALINK_GPIO_PIN_COUNT
#define LUMALINK_GPIO_PIN_COUNT 30
#endif
static constexpr uint16_t GpioPinCount = LUMALINK_GPIO_PIN_COUNT;

#ifndef LUMALINK_PIO_UNIT_COUNT
#define LUMALINK_PIO_UNIT_COUNT 2
#endif
static constexpr uint16_t PioUnitCount = LUMALINK_PIO_UNIT_COUNT;

#ifndef LUMALINK_PIO_STATE_MACHINE_COUNT
#define LUMALINK_PIO_STATE_MACHINE_COUNT 8
#endif
static constexpr uint16_t PioStateMachineCount = LUMALINK_PIO_STATE_MACHINE_COUNT;

#ifndef LUMALINK_DMA_CHANNEL_COUNT
#define LUMALINK_DMA_CHANNEL_COUNT 12
#endif
static constexpr uint16_t DmaChannelCount = LUMALINK_DMA_CHANNEL_COUNT;

#if defined(PICO_W) || defined(PICO2_W) || defined(WIFI_ENABLED)
#ifndef LUMALINK_WIFI_RESERVED_PIO_UNIT
#define LUMALINK_WIFI_RESERVED_PIO_UNIT 1
#endif
static constexpr uint16_t WifiReservedPioUnit = LUMALINK_WIFI_RESERVED_PIO_UNIT;

#ifndef LUMALINK_WIFI_RESERVED_DMA_CHANNEL_A
#define LUMALINK_WIFI_RESERVED_DMA_CHANNEL_A 10
#endif
static constexpr uint16_t WifiReservedDmaChannelA = LUMALINK_WIFI_RESERVED_DMA_CHANNEL_A;

#ifndef LUMALINK_WIFI_RESERVED_DMA_CHANNEL_B
#define LUMALINK_WIFI_RESERVED_DMA_CHANNEL_B 11
#endif
static constexpr uint16_t WifiReservedDmaChannelB = LUMALINK_WIFI_RESERVED_DMA_CHANNEL_B;
#endif

#ifndef LUMALINK_SPI_BUS_COUNT
#define LUMALINK_SPI_BUS_COUNT 2
#endif
static constexpr uint16_t SpiBusCount = LUMALINK_SPI_BUS_COUNT;

#ifndef LUMALINK_I2C_BUS_COUNT
#define LUMALINK_I2C_BUS_COUNT 2
#endif
static constexpr uint16_t I2cBusCount = LUMALINK_I2C_BUS_COUNT;

#ifndef LUMALINK_UART_COUNT
#define LUMALINK_UART_COUNT 2
#endif
static constexpr uint16_t UartCount = LUMALINK_UART_COUNT;

#ifndef LUMALINK_PWM_SLICE_COUNT
#define LUMALINK_PWM_SLICE_COUNT 8
#endif
static constexpr uint16_t PwmSliceCount = LUMALINK_PWM_SLICE_COUNT;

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

} // namespace LumaLink
