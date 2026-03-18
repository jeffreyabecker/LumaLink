#pragma once

#include <cstdint>
#include <string_view>

namespace PicoLED
{

class EffectManager;
class Kernel;
class PaletteCatalogStore;

class Module
{
  public:
    static constexpr uint16_t StartupRequiredRank = 0;

    explicit Module(std::string_view name, uint16_t rank = 100, bool critical = false)
        : name_(name), rank_(rank), critical_(critical)
    {
    }

    virtual ~Module() = default;

    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;

    [[nodiscard]] std::string_view name() const { return name_; }

    [[nodiscard]] uint16_t rank() const { return rank_; }

    [[nodiscard]] bool isCritical() const { return critical_ || rank_ == StartupRequiredRank; }

    virtual bool boot(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }
    virtual bool initialize(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool configure(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool configure(EffectManager& effectManager) { return registerEffects(effectManager); }

    virtual bool configure(PaletteCatalogStore& paletteCatalogStore) { return registerPalettes(paletteCatalogStore); }

    virtual bool setup(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool run(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual bool registerEffects(EffectManager& effectManager)
    {
        (void)effectManager;
        return true;
    }

    virtual bool registerPalettes(PaletteCatalogStore& paletteCatalogStore)
    {
        (void)paletteCatalogStore;
        return true;
    }

    virtual bool begin(Kernel& kernel)
    {
        (void)kernel;
        return true;
    }

    virtual void loop(Kernel& kernel) { (void)kernel; }

  private:
    std::string_view name_;
    uint16_t rank_ = 100;
    bool critical_ = false;
};

} // namespace PicoLED