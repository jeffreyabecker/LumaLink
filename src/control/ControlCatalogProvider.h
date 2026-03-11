#pragma once

#include <string_view>
#include <vector>

#include "control/ControlSupport.h"

namespace PicoLED
{

struct GetControlCatalogQuery
{
    static constexpr std::string_view TypeKey = "query.control.catalog";
    static constexpr std::string_view JsonSchema = R"json({"type":"object","properties":{}})json";

    [[nodiscard]] static GetControlCatalogQuery fromJsonObject(const JsonObjectConst& json)
    {
        (void)json;
        return GetControlCatalogQuery{};
    }

    [[nodiscard]] JsonObject toJsonObject() const
    {
        jsonDocument_.clear();
        return jsonDocument_.to<JsonObject>();
    }

  private:
    mutable JsonDocument jsonDocument_;
};

class ControlCatalogProvider
{
  public:
    [[nodiscard]] bool registerContract(ControlContractDescriptor descriptor);

    template <typename TCommand>
        requires IsCommandContract<TCommand>
    [[nodiscard]] bool registerCommandContract(std::string_view provider, std::string_view responseSchema = {})
    {
        return registerContract(makeCommandContractDescriptor<TCommand>(provider, responseSchema));
    }

    template <typename TQuery, typename TResponse>
        requires IsCommandContract<TQuery> && IsReadModelContract<TResponse>
    [[nodiscard]] bool registerQueryContract(std::string_view provider)
    {
        return registerContract(makeQueryContractDescriptor<TQuery, TResponse>(provider));
    }

    [[nodiscard]] bool hasContract(std::string_view id) const;
    [[nodiscard]] std::vector<ControlContractDescriptor> contracts() const;
    [[nodiscard]] ControlCatalogReadModel snapshot(uint32_t stateVersion = 0) const;
    [[nodiscard]] uint32_t catalogGeneration() const;
    [[nodiscard]] bool unregisterProvider(std::string_view provider);

  private:
    std::vector<ControlContractDescriptor> contracts_;
    uint32_t catalogGeneration_ = 0;
};

class ControlCatalogQueryHandler : public IQueryHandler<GetControlCatalogQuery, ControlCatalogReadModel>
{
  public:
    void bind(const ControlCatalogProvider& provider);

    QueryResult<ControlCatalogReadModel> execute(const GetControlCatalogQuery& query,
                                                 const QueryContext& context) override;

  private:
    const ControlCatalogProvider* provider_ = nullptr;
};

} // namespace PicoLED