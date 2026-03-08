#include "kernel/HardwareManager.h"

#include <algorithm>

namespace PicoLED
{

namespace
{

constexpr std::array<HardwareResourcePool, 8> DefaultResourcePools = {{
    {HardwareResourceType::GpioPin, GpioPinCount, true},
    {HardwareResourceType::PioUnit, PioUnitCount, true},
    {HardwareResourceType::PioStateMachine, PioStateMachineCount, true},
    {HardwareResourceType::DmaChannel, DmaChannelCount, true},
    {HardwareResourceType::SpiBus, SpiBusCount, true},
    {HardwareResourceType::I2cBus, I2cBusCount, true},
    {HardwareResourceType::Uart, UartCount, true},
    {HardwareResourceType::PwmSlice, PwmSliceCount, true},
}};

} // namespace

HardwareManager::HardwareManager(ConfigurationManager& configManager)
    : configManager_(configManager)
{
}

bool HardwareManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    if (!configManager_.ready())
    {
        return false;
    }

    resourcePoolCount_ = DefaultResourcePools.size();
    std::copy(DefaultResourcePools.begin(), DefaultResourcePools.end(), resourcePools_.begin());
    allocationCount_ = 0;
    reservePlatformResources();
    initialized_ = true;
    return true;
}

bool HardwareManager::ready() const
{
    return initialized_;
}

std::span<const HardwareResourcePool> HardwareManager::resourcePools() const
{
    return std::span<const HardwareResourcePool>(resourcePools_.data(), resourcePoolCount_);
}

std::span<const HardwareAllocation> HardwareManager::allocations() const
{
    return std::span<const HardwareAllocation>(allocations_.data(), allocationCount_);
}

uint16_t HardwareManager::totalCount(HardwareResourceType type) const
{
    for (const HardwareResourcePool& pool : resourcePools())
    {
        if (pool.type == type)
        {
            return pool.totalCount;
        }
    }

    return 0;
}

uint16_t HardwareManager::allocatedCount(HardwareResourceType type) const
{
    uint16_t count = 0;
    for (const HardwareAllocation& allocation : allocations())
    {
        if (allocation.type == type)
        {
            count += 1;
        }
    }

    return count;
}

uint16_t HardwareManager::availableCount(HardwareResourceType type) const
{
    const uint16_t total = totalCount(type);
    const uint16_t allocated = allocatedCount(type);
    return allocated <= total ? static_cast<uint16_t>(total - allocated) : 0;
}

std::size_t HardwareManager::allocationCountFor(HardwareOwner owner, std::string_view ownerKey) const
{
    std::size_t count = 0;
    for (const HardwareAllocation& allocation : allocations())
    {
        if (isOwnedBy(allocation, owner, ownerKey))
        {
            count += 1;
        }
    }

    return count;
}

std::size_t HardwareManager::allocationsFor(HardwareOwner owner,
                                            std::string_view ownerKey,
                                            std::span<HardwareAllocation> destination) const
{
    std::size_t writeCount = 0;
    for (const HardwareAllocation& allocation : allocations())
    {
        if (!isOwnedBy(allocation, owner, ownerKey))
        {
            continue;
        }

        if (writeCount < destination.size())
        {
            destination[writeCount] = allocation;
        }

        writeCount += 1;
    }

    return writeCount;
}

bool HardwareManager::isAllocated(HardwareResourceType type, uint16_t index) const
{
    return findAllocation(type, index) >= 0;
}

bool HardwareManager::allocate(const HardwareClaimRequest& request)
{
    if (!initialized_)
    {
        return false;
    }

    if (!supports(request.type, request.index) || isAllocated(request.type, request.index))
    {
        return false;
    }

    if (allocationCount_ >= allocations_.size())
    {
        return false;
    }

    HardwareAllocation& allocation = allocations_[allocationCount_];
    allocation.type = request.type;
    allocation.index = request.index;
    allocation.owner = request.owner;
    copyLabel(allocation.ownerKey, request.ownerKey);
    copyLabel(allocation.purpose, request.purpose);
    allocationCount_ += 1;
    return true;
}

bool HardwareManager::release(HardwareResourceType type,
                              uint16_t index,
                              HardwareOwner owner,
                              std::string_view ownerKey)
{
    if (!initialized_)
    {
        return false;
    }

    const int allocationIndex = findAllocation(type, index);
    if (allocationIndex < 0)
    {
        return false;
    }

    const HardwareAllocation& allocation = allocations_[static_cast<std::size_t>(allocationIndex)];
    if (allocation.owner != owner || std::string_view(allocation.ownerKey.data()) != ownerKey)
    {
        return false;
    }

    for (std::size_t shiftIndex = static_cast<std::size_t>(allocationIndex); shiftIndex + 1 < allocationCount_; ++shiftIndex)
    {
        allocations_[shiftIndex] = allocations_[shiftIndex + 1];
    }

    allocationCount_ -= 1;
    return true;
}

void HardwareManager::releaseAll(HardwareOwner owner, std::string_view ownerKey)
{
    std::size_t writeIndex = 0;
    for (std::size_t readIndex = 0; readIndex < allocationCount_; ++readIndex)
    {
        const HardwareAllocation& allocation = allocations_[readIndex];
        if (allocation.owner == owner && std::string_view(allocation.ownerKey.data()) == ownerKey)
        {
            continue;
        }

        if (writeIndex != readIndex)
        {
            allocations_[writeIndex] = allocations_[readIndex];
        }

        writeIndex += 1;
    }

    allocationCount_ = writeIndex;
}

void HardwareManager::reservePlatformResources()
{
#if defined(PICO_W) || defined(PICO2_W) || defined(WIFI_ENABLED)
    (void)allocate(HardwareClaimRequest{
        .type = HardwareResourceType::PioUnit,
        .index = WifiReservedPioUnit,
        .owner = HardwareOwner::Cyw43WifiStack,
        .ownerKey = "cyw43",
        .purpose = "wifi-pio",
    });

    (void)allocate(HardwareClaimRequest{
        .type = HardwareResourceType::DmaChannel,
        .index = WifiReservedDmaChannelA,
        .owner = HardwareOwner::Cyw43WifiStack,
        .ownerKey = "cyw43",
        .purpose = "wifi-dma-a",
    });

    (void)allocate(HardwareClaimRequest{
        .type = HardwareResourceType::DmaChannel,
        .index = WifiReservedDmaChannelB,
        .owner = HardwareOwner::Cyw43WifiStack,
        .ownerKey = "cyw43",
        .purpose = "wifi-dma-b",
    });
#endif
}

bool HardwareManager::isOwnedBy(const HardwareAllocation& allocation, HardwareOwner owner, std::string_view ownerKey) const
{
    return allocation.owner == owner && std::string_view(allocation.ownerKey.data()) == ownerKey;
}

bool HardwareManager::supports(HardwareResourceType type, uint16_t index) const
{
    return index < totalCount(type);
}

int HardwareManager::findAllocation(HardwareResourceType type, uint16_t index) const
{
    for (std::size_t allocationIndex = 0; allocationIndex < allocationCount_; ++allocationIndex)
    {
        const HardwareAllocation& allocation = allocations_[allocationIndex];
        if (allocation.type == type && allocation.index == index)
        {
            return static_cast<int>(allocationIndex);
        }
    }

    return -1;
}

void HardwareManager::copyLabel(std::array<char, 32>& destination, std::string_view source)
{
    destination.fill('\0');

    const std::size_t copyLength = std::min(destination.size() - 1, source.size());
    for (std::size_t index = 0; index < copyLength; ++index)
    {
        destination[index] = source[index];
    }
}

} // namespace PicoLED
