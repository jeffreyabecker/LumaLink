#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <ArduinoJson.h>
#include <LumaLinkJson.h>
#include <LumaLinkPlatform.h>

namespace lumalink
{

#ifndef LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT
#define LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT (1)
#endif

class ConfigurationManager
{
  public:
    explicit ConfigurationManager(lumalink::platform::filesystem::IFileSystem& filesystem, const char* configPath);
    explicit ConfigurationManager(lumalink::platform::filesystem::IFileSystem& filesystem, std::string configPath)
        : ConfigurationManager(filesystem, configPath.c_str())
    {
    }

    enum class DocumentFormat : uint8_t
    {
        Json = 0,
        MessagePack = 1,
    };

    static constexpr DocumentFormat PreferredDocumentFormat =
        LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT == 0 ? DocumentFormat::Json : DocumentFormat::MessagePack;
    static constexpr DocumentFormat AlternateDocumentFormat =
        PreferredDocumentFormat == DocumentFormat::Json ? DocumentFormat::MessagePack : DocumentFormat::Json;
    static constexpr const char* JsonExtension = ".json";
    static constexpr const char* MessagePackExtension = ".msgpack";
    static constexpr DocumentFormat alternateDocumentFormatForFormat(DocumentFormat format)
    {
        return format == DocumentFormat::Json ? DocumentFormat::MessagePack : DocumentFormat::Json;
    }
    static constexpr const char* documentFormatExtension(DocumentFormat format)
    {
        switch (format)
        {
            case DocumentFormat::Json:
                return JsonExtension;
            case DocumentFormat::MessagePack:
                return MessagePackExtension;
            default:
                return "";
        }
    }
    static std::string withExtension(std::string_view documentKey, DocumentFormat format)
    {
        std::string key(stripExtension(documentKey));

        key += documentFormatExtension(format);
        return key;
    }
    static std::string_view stripExtension(std::string_view documentKey)
    {
        size_t dotPos = documentKey.find_last_of('.');
        size_t slashPos = documentKey.find_last_of('/');
        if (dotPos != std::string_view::npos && (slashPos == std::string_view::npos || dotPos > slashPos))
        {
            return documentKey.substr(0, dotPos);
        }
        return documentKey;
    }

    template <typename TDocument, typename TDocumentSpec, typename TBinding = void>
    std::optional<TDocument> readDocumentModel(std::string_view documentKey) const
    {
        const std::string baseDocumentKey(stripExtension(documentKey));
        const DocumentFormat format = endsWith(documentKey, JsonExtension)          ? DocumentFormat::Json
                                      : endsWith(documentKey, MessagePackExtension) ? DocumentFormat::MessagePack
                                                                                    : PreferredDocumentFormat;
        const std::string typedDocumentKey = withExtension(baseDocumentKey, format);
        const std::string alternateDocumentKey =
            withExtension(baseDocumentKey, alternateDocumentFormatForFormat(format));

        std::optional<std::vector<uint8_t>> document;
        if (exists(typedDocumentKey))
        {
            document = readDocument(typedDocumentKey);
        }
        else if (exists(alternateDocumentKey))
        {
            document = readDocument(alternateDocumentKey);
        }
        else if (exists(baseDocumentKey))
        {
            document = readDocument(baseDocumentKey);
        }

        if (!document.has_value() || document->empty())
        {
            return std::nullopt;
        }

        JsonDocument jsonDocument;
        DeserializationError error = deserializeJson(jsonDocument, *document);
        if (error)
        {
            error = deserializeMsgPack(jsonDocument, *document);
        }

        if (error)
        {
            return std::nullopt;
        }

        const auto decoded = [&]() -> json::expected<TDocument>
        {
            if constexpr (std::is_void_v<TBinding>)
            {
                return json::deserialize<TDocument, TDocumentSpec>(jsonDocument.as<JsonVariantConst>());
            }

            return json::deserialize<TDocument, TDocumentSpec, TBinding>(jsonDocument.as<JsonVariantConst>());
        }();

        if (!decoded.has_value())
        {
            return std::nullopt;
        }

        return *decoded;
    }

    template <typename TDocument, typename TDocumentSpec, typename TBinding = void>
    bool writeDocumentModel(std::string_view documentKey, const TDocument& document) const
    {
        JsonDocument jsonDocument;
        const bool serialized = [&]() -> bool
        {
            if constexpr (std::is_void_v<TBinding>)
            {
                return json::serialize<TDocumentSpec, TDocument>(document, jsonDocument).has_value();
            }

            return json::serialize<TDocumentSpec, TDocument, TBinding>(document, jsonDocument).has_value();
        }();

        if (!serialized)
        {
            return false;
        }

        const DocumentFormat format = endsWith(documentKey, JsonExtension)          ? DocumentFormat::Json
                                      : endsWith(documentKey, MessagePackExtension) ? DocumentFormat::MessagePack
                                                                                    : PreferredDocumentFormat;
        const std::string baseDocumentKey(stripExtension(documentKey));
        const std::string typedDocumentKey = withExtension(baseDocumentKey, format);
        const std::string alternateDocumentKey =
            withExtension(baseDocumentKey, alternateDocumentFormatForFormat(format));

        std::vector<uint8_t> content;
        if (format == DocumentFormat::Json)
        {
            const size_t contentSize = measureJson(jsonDocument) + 1;
            content.resize(contentSize);
            const size_t written = serializeJson(jsonDocument, content.data(), contentSize);
            if (written == 0)
            {
                return false;
            }

            content.resize(written);
        }
        else
        {
            const size_t contentSize = measureMsgPack(jsonDocument);
            content.resize(contentSize);
            const size_t written = serializeMsgPack(jsonDocument, content.data(), contentSize);
            if (written == 0)
            {
                return false;
            }

            content.resize(written);
        }

        ConfigurationManager& manager = const_cast<ConfigurationManager&>(*this);
        if (!manager.writeDocument(typedDocumentKey, content))
        {
            return false;
        }

        manager.removeDocument(alternateDocumentKey);
        manager.removeDocument(baseDocumentKey);
        return true;
    }

    bool removeDocumentModel(std::string_view documentKey) const
    {
        const std::string baseDocumentKey(stripExtension(documentKey));
        const DocumentFormat format = endsWith(documentKey, JsonExtension)          ? DocumentFormat::Json
                                      : endsWith(documentKey, MessagePackExtension) ? DocumentFormat::MessagePack
                                                                                    : PreferredDocumentFormat;
        const std::string typedDocumentKey = withExtension(baseDocumentKey, format);
        const std::string alternateDocumentKey =
            withExtension(baseDocumentKey, alternateDocumentFormatForFormat(format));

        ConfigurationManager& manager = const_cast<ConfigurationManager&>(*this);
        const bool removedTyped = manager.removeDocument(typedDocumentKey);
        const bool removedAlternate = manager.removeDocument(alternateDocumentKey);
        const bool removedBase = manager.removeDocument(baseDocumentKey);
        return removedTyped || removedAlternate || removedBase;
    }

    std::optional<std::vector<uint8_t>> readDocument(std::string_view documentKey) const;

    bool writeDocument(std::string_view documentKey, std::span<const uint8_t> content);

    bool removeDocument(std::string_view documentKey);
    bool exists(std::string_view documentKey) const;

    std::vector<std::string> listDocuments(std::string_view directoryKey) const;

  private:
    static bool endsWith(std::string_view value, std::string_view suffix)
    {
        return value.size() >= suffix.size() && value.substr(value.size() - suffix.size()) == suffix;
    }

    bool ensureParentDirectory(std::string_view documentKey);
    std::string documentPath(std::string_view documentKey) const;

    lumalink::platform::filesystem::IFileSystem& filesystem_;
    std::string configPath_;
};

template <typename TDocument, typename TDocumentSpec> class TypedConfigManager
{
  private:
    struct Keys
    {
        std::string typedDocumentKey;
        std::string alternateDocumentKey;
        std::string baseDocumentKey;
    };
    static Keys generateKeys(std::string_view documentKey, ConfigurationManager::DocumentFormat format)
    {
        const std::string baseDocumentKey(ConfigurationManager::stripExtension(documentKey));
        const std::string typedDocumentKey = ConfigurationManager::withExtension(baseDocumentKey, format);
        const std::string alternateDocumentKey = ConfigurationManager::withExtension(
            baseDocumentKey, ConfigurationManager::alternateDocumentFormatForFormat(format));
        return {typedDocumentKey, alternateDocumentKey, baseDocumentKey};
    }

  public:
    TypedConfigManager(ConfigurationManager& configurationManager,
                       ConfigurationManager::DocumentFormat format = ConfigurationManager::PreferredDocumentFormat)
        : configurationManager_(configurationManager), documentFormat_(format)
    {
    }

    std::optional<TDocument> read(std::string_view documentKey) const
    {
        const auto keys = generateKeys(documentKey, documentFormat_);

        std::optional<std::vector<uint8_t>> documentData = std::nullopt;
        if (configurationManager_.exists(keys.typedDocumentKey))
        {
            documentData = configurationManager_.readDocument(keys.typedDocumentKey);
            return deserialize(documentData, documentFormat_);
        }
        else if (configurationManager_.exists(keys.alternateDocumentKey))
        {
            documentData = configurationManager_.readDocument(keys.alternateDocumentKey);
            return deserialize(documentData, ConfigurationManager::alternateDocumentFormatForFormat(documentFormat_));
        }
        else
        {
            return std::nullopt;
        }
    }

    bool write(std::string_view documentKey, const TDocument& document) const
    {
        auto data = serialize(document, documentFormat_);
        if (!data.has_value())
        {
            return false;
        }

        const auto keys = generateKeys(documentKey, documentFormat_);
        if (!configurationManager_.writeDocument(keys.typedDocumentKey, *data))
        {
            return false;
        }

        configurationManager_.removeDocument(keys.alternateDocumentKey);
        configurationManager_.removeDocument(keys.baseDocumentKey);
        return true;
    }

    bool remove(std::string_view documentKey) const
    {
        const auto keys = generateKeys(documentKey, documentFormat_);
        bool result = false;
        const bool removedTyped = configurationManager_.removeDocument(keys.typedDocumentKey);
        const bool removedAlternate = configurationManager_.removeDocument(keys.alternateDocumentKey);
        const bool removedBase = configurationManager_.removeDocument(keys.baseDocumentKey);
        result = removedTyped || removedAlternate || removedBase;
        return result;
    }
    std::vector<std::string> listDocuments(std::string_view directoryKey)
    {
        auto keys = configurationManager_.listDocuments(directoryKey);

        for (std::string& key : keys)
        {
            key = std::string(ConfigurationManager::stripExtension(key));
        }

        return keys;
    }

  private:
    ConfigurationManager& configurationManager_;

    ConfigurationManager::DocumentFormat documentFormat_;
    static std::optional<TDocument> deserialize(const std::optional<std::vector<uint8_t>>& documentData,
                                                ConfigurationManager::DocumentFormat format)
    {
        if (!documentData.has_value() || documentData->empty())
        {
            return std::nullopt;
        }
        JsonDocument jsonDoc;
        if (format == ConfigurationManager::DocumentFormat::Json)
        {
            DeserializationError error = deserializeJson(jsonDoc, *documentData);
            if (error)
            {
                return std::nullopt;
            }
        }
        else if (format == ConfigurationManager::DocumentFormat::MessagePack)
        {
            DeserializationError error = deserializeMsgPack(jsonDoc, *documentData);
            if (error)
            {
                return std::nullopt;
            }
        }
        else
        {
            return std::nullopt;
        }

        const auto result = json::deserialize<TDocument, TDocumentSpec>(jsonDoc.as<JsonVariantConst>());
        if (!result.has_value())
        {
            return std::nullopt;
        }

        return *result;
    }
    static std::optional<std::vector<uint8_t>> serialize(const TDocument& document,
                                                         ConfigurationManager::DocumentFormat format)
    {
        JsonDocument jsonDoc;
        if (!json::serialize<TDocumentSpec>(document, jsonDoc).has_value())
        {
            return std::nullopt;
        }
        if (format == ConfigurationManager::DocumentFormat::Json)
        {
            std::vector<uint8_t> content;
            const size_t contentSize = measureJson(jsonDoc) + 1;
            content.resize(contentSize);
            const size_t written = serializeJson(jsonDoc, content.data(), contentSize);
            if (written == 0)
            {
                return std::nullopt;
            }

            content.resize(written);
            return content;
        }
        else if (format == ConfigurationManager::DocumentFormat::MessagePack)
        {
            std::vector<uint8_t> content;
            const size_t contentSize = measureMsgPack(jsonDoc);
            content.resize(contentSize);
            const size_t written = serializeMsgPack(jsonDoc, content.data(), contentSize);
            if (written == 0)
            {
                return std::nullopt;
            }

            content.resize(written);
            return content;
        }
        else
        {
            return std::nullopt;
        }
    }
};
} // namespace lumalink
