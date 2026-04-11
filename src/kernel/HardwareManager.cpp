#include "kernel/HardwareManager.h"

#include <algorithm>

namespace lumalink
{

bool HardwareManager::registerPool(HardwareResourcePool pool)
{
    if (pool.resourceType.empty() || pool.totalCount == 0)
    {
        return false;
    }

    for (const HardwareResourcePool& existingPool : resourcePools())
    {
        if (existingPool.resourceType == pool.resourceType)
        {
            return false;
        }
    }

    if (resourcePoolCount_ >= resourcePools_.size())
    {
        return false;
    }

    HardwareResourcePool& registeredPool = resourcePools_[resourcePoolCount_];
    registeredPool.resourceType = std::move(pool.resourceType);
    registeredPool.totalCount = pool.totalCount;
    registeredPool.allocatedCount = 0;
    registeredPool.availableCount = pool.totalCount;
    registeredPool.individuallyAddressable = pool.individuallyAddressable;
    resourcePoolCount_ += 1;

    if (initialized_)
    {
        refreshResourcePoolAvailability();
    }

    return true;
}

bool HardwareManager::begin()
{
    if (initialized_)
    {
        return true;
    }

    allocationCount_ = 0;
    initialized_ = true;
    reservePlatformResources();
    refreshResourcePoolAvailability();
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

uint16_t HardwareManager::totalCount(HardwareResourceType resourceType) const
{
    for (const HardwareResourcePool& pool : resourcePools())
    {
        if (pool.resourceType == resourceType)
        {
            return pool.totalCount;
        }
    }

    return 0;
}

uint16_t HardwareManager::allocatedCount(HardwareResourceType resourceType) const
{
    for (const HardwareResourcePool& pool : resourcePools())
    {
        if (pool.resourceType == resourceType)
        {
            return pool.allocatedCount;
        }
    }

    return 0;
}

uint16_t HardwareManager::availableCount(HardwareResourceType resourceType) const
{
    for (const HardwareResourcePool& pool : resourcePools())
    {
        if (pool.resourceType == resourceType)
        {
            return pool.availableCount;
        }
    }

    return 0;
}

std::size_t HardwareManager::allocationCountFor(std::string_view owner, std::string_view ownerKey) const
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

std::size_t HardwareManager::allocationsFor(std::string_view owner, std::string_view ownerKey,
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

bool HardwareManager::isAllocated(HardwareResourceType resourceType, uint16_t index) const
{
    return findAllocation(resourceType, index) >= 0;
}

bool HardwareManager::allocate(const HardwareClaimRequest& request)
{
    if (!initialized_)
    {
        return false;
    }

    if (!supports(request.resourceType, request.index) || isAllocated(request.resourceType, request.index))
    {
        return false;
    }

    if (allocationCount_ >= allocations_.size())
    {
        return false;
    }

    HardwareAllocation& allocation = allocations_[allocationCount_];
    allocation.resourceType = request.resourceType;
    allocation.index = request.index;
    allocation.owner = std::move(request.owner);
    copyLabel(allocation.ownerKey, request.ownerKey);
    copyLabel(allocation.purpose, request.purpose);
    allocationCount_ += 1;
    refreshResourcePoolAvailability();
    return true;
}

bool HardwareManager::release(HardwareResourceType resourceType, uint16_t index, std::string_view owner,
                              std::string_view ownerKey)
{
    if (!initialized_)
    {
        return false;
    }

    const int allocationIndex = findAllocation(resourceType, index);
    if (allocationIndex < 0)
    {
        return false;
    }

    const HardwareAllocation& allocation = allocations_[static_cast<std::size_t>(allocationIndex)];
    if (allocation.owner != owner || std::string_view(allocation.ownerKey.data()) != ownerKey)
    {
        return false;
    }

    for (std::size_t shiftIndex = static_cast<std::size_t>(allocationIndex); shiftIndex + 1 < allocationCount_;
         ++shiftIndex)
    {
        allocations_[shiftIndex] = allocations_[shiftIndex + 1];
    }

    allocationCount_ -= 1;
    refreshResourcePoolAvailability();
    return true;
}

void HardwareManager::releaseAll(std::string_view owner, std::string_view ownerKey)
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
    refreshResourcePoolAvailability();
}

void HardwareManager::reservePlatformResources()
{
#if defined(PICO_W) || defined(PICO2_W) || defined(WIFI_ENABLED)
    (void)allocate(HardwareClaimRequest{
        .resourceType = "pioUnit",
        .index = WifiReservedPioUnit,
        .owner = "cyw43WifiStack",
        .ownerKey = "cyw43",
        .purpose = "wifi-pio",
    });

    (void)allocate(HardwareClaimRequest{
        .resourceType = "dmaChannel",
        .index = WifiReservedDmaChannelA,
        .owner = "cyw43WifiStack",
        .ownerKey = "cyw43",
        .purpose = "wifi-dma-a",
    });

    (void)allocate(HardwareClaimRequest{
        .resourceType = "dmaChannel",
        .index = WifiReservedDmaChannelB,
        .owner = "cyw43WifiStack",
        .ownerKey = "cyw43",
        .purpose = "wifi-dma-b",
    });
#endif
}

void HardwareManager::refreshResourcePoolAvailability()
{
    for (std::size_t poolIndex = 0; poolIndex < resourcePoolCount_; ++poolIndex)
    {
        HardwareResourcePool& pool = resourcePools_[poolIndex];
        uint16_t allocated = 0;
        for (std::size_t allocationIndex = 0; allocationIndex < allocationCount_; ++allocationIndex)
        {
            if (allocations_[allocationIndex].resourceType == pool.resourceType)
            {
                allocated += 1;
            }
        }

        pool.allocatedCount = allocated;
        pool.availableCount = allocated <= pool.totalCount ? static_cast<uint16_t>(pool.totalCount - allocated) : 0;
    }
}

bool HardwareManager::isOwnedBy(const HardwareAllocation& allocation, std::string_view owner,
                                std::string_view ownerKey) const
{
    return allocation.owner == owner && std::string_view(allocation.ownerKey.data()) == ownerKey;
}

bool HardwareManager::supports(HardwareResourceType resourceType, uint16_t index) const
{
    return index < totalCount(resourceType);
}

int HardwareManager::findAllocation(HardwareResourceType resourceType, uint16_t index) const
{
    for (std::size_t allocationIndex = 0; allocationIndex < allocationCount_; ++allocationIndex)
    {
        const HardwareAllocation& allocation = allocations_[allocationIndex];
        if (allocation.resourceType == resourceType && allocation.index == index)
        {
            return static_cast<int>(allocationIndex);
        }
    }

    return -1;
}

void HardwareManager::copyLabel(std::string& destination, std::string_view source)
{
    destination.assign(source);
}

} // namespace lumalink
