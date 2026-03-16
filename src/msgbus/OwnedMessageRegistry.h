#pragma once

#include <algorithm>
#include <concepts>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace PicoLED
{

template <typename TRegistration>
concept OwnedMessageRegistrationEntry = requires(TRegistration registration) {
    { registration.messageId } -> std::convertible_to<std::string_view>;
    { registration.owner } -> std::convertible_to<std::string_view>;
};

template <OwnedMessageRegistrationEntry TRegistration> class OwnedMessageRegistry
{
  public:
    [[nodiscard]] bool registerHandler(TRegistration registration)
    {
        if (findRegistration(registration.messageId) != nullptr)
        {
            return false;
        }

        handlers_.push_back(std::move(registration));
        return true;
    }

    void unregisterOwner(std::string_view owner)
    {
        handlers_.erase(std::remove_if(handlers_.begin(), handlers_.end(), [owner](const TRegistration& registration)
                                       { return registration.owner == owner; }),
                        handlers_.end());
    }

    [[nodiscard]] std::vector<std::string> registeredMessageIdsForOwner(std::string_view owner) const
    {
        std::vector<std::string> ids;
        for (const TRegistration& registration : handlers_)
        {
            if (registration.owner == owner)
            {
                ids.emplace_back(registration.messageId);
            }
        }

        std::sort(ids.begin(), ids.end());
        return ids;
    }

    [[nodiscard]] std::size_t handlerCount() const { return handlers_.size(); }

    [[nodiscard]] TRegistration* findRegistration(std::string_view messageId)
    {
        for (TRegistration& registration : handlers_)
        {
            if (registration.messageId == messageId)
            {
                return &registration;
            }
        }

        return nullptr;
    }

    [[nodiscard]] const TRegistration* findRegistration(std::string_view messageId) const
    {
        for (const TRegistration& registration : handlers_)
        {
            if (registration.messageId == messageId)
            {
                return &registration;
            }
        }

        return nullptr;
    }

  private:
    std::vector<TRegistration> handlers_;
};

} // namespace PicoLED