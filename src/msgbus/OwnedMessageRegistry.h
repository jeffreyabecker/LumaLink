#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace PicoLED
{

template <typename THandlerBase> struct OwnedMessageRegistration
{
    std::string_view messageId;
    std::string_view owner;
    THandlerBase* handler = nullptr;
};

template <typename THandlerBase> class OwnedMessageRegistry
{
  public:
    [[nodiscard]] bool registerHandler(std::string_view messageId, std::string_view owner, THandlerBase& handler)
    {
        if (find(messageId) != nullptr)
        {
            return false;
        }

        handlers_.push_back(OwnedMessageRegistration<THandlerBase>{
            .messageId = messageId,
            .owner = owner,
            .handler = &handler,
        });
        return true;
    }

    void unregisterOwner(std::string_view owner)
    {
        handlers_.erase(std::remove_if(handlers_.begin(), handlers_.end(),
                                       [owner](const OwnedMessageRegistration<THandlerBase>& registration)
                                       { return registration.owner == owner; }),
                        handlers_.end());
    }

    [[nodiscard]] std::vector<std::string> registeredMessageIdsForOwner(std::string_view owner) const
    {
        std::vector<std::string> ids;
        for (const OwnedMessageRegistration<THandlerBase>& registration : handlers_)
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

    [[nodiscard]] THandlerBase* find(std::string_view messageId)
    {
        for (OwnedMessageRegistration<THandlerBase>& registration : handlers_)
        {
            if (registration.messageId == messageId)
            {
                return registration.handler;
            }
        }

        return nullptr;
    }

    [[nodiscard]] THandlerBase* find(std::string_view messageId) const
    {
        for (const OwnedMessageRegistration<THandlerBase>& registration : handlers_)
        {
            if (registration.messageId == messageId)
            {
                return registration.handler;
            }
        }

        return nullptr;
    }

  private:
    std::vector<OwnedMessageRegistration<THandlerBase>> handlers_;
};

} // namespace PicoLED