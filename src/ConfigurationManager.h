#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <ArduinoJson.h>
#include <LumaLinkJson.h>
#include <LumaLinkPlatform.h>

namespace lumalink
{

#ifndef LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT
#define LUMALINK_TYPED_CONFIG_PREFERRED_DOCUMENT_FORMAT (1)
#endif

struct ConfigDocument
{
    bool exists = false;
    std::vector<uint8_t> content;
};

class ConfigurationManager
{
  public:
    explicit ConfigurationManager(lumalink::platform::filesystem::IFileSystem& filesystem, const char* configPath);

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

    template <typename TDocument, typename TDocumentSpec>
    std::optional<TDocument> readDocumentModel(std::string_view documentKey) const
    {
        const ConfigDocument document = const_cast<ConfigurationManager&>(*this).readDocument(documentKey);
        if (!document.exists || document.content.empty())
        {
            return std::nullopt;
        }

        JsonDocument jsonDocument;
        DeserializationError error = deserializeJson(jsonDocument, document.content);
        if (error)
        {
            error = deserializeMsgPack(jsonDocument, document.content);
        }

        if (error)
        {
            return std::nullopt;
        }

        return json::deserialize<TDocument, TDocumentSpec>(jsonDocument.as<JsonVariantConst>());
    }

    template <typename TDocument, typename TDocumentSpec>
    bool writeDocumentModel(std::string_view documentKey, const TDocument& document) const
    {
        JsonDocument jsonDocument;
        if (!json::serialize<TDocumentSpec>(document, jsonDocument).has_value())
        {
            return false;
        }

        std::vector<uint8_t> content;
        const DocumentFormat format = endsWith(documentKey, JsonExtension)
                                          ? DocumentFormat::Json
                                          : endsWith(documentKey, MessagePackExtension) ? DocumentFormat::MessagePack
                                                                                         : PreferredDocumentFormat;
        if (format == DocumentFormat::Json)
        {
            if (serializeJson(jsonDocument, content) == 0)
            {
                return false;
            }
        }
        else
        {
            if (serializeMsgPack(jsonDocument, content) == 0)
            {
                return false;
            }
        }

        return const_cast<ConfigurationManager&>(*this).writeDocument(documentKey, content);
    }

    bool removeDocumentModel(std::string_view documentKey) const
    {
        const std::string path = documentPath(documentKey);
        if (!filesystem_.exists(path.c_str()))
        {
            return false;
        }

        return filesystem_.remove(path.c_str());
    }

    ConfigDocument readDocument(std::string_view documentKey);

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


template <typename TDocument, typename TDocumentSpec> class TypedConfig
{
  public:
    TypedConfig(ConfigurationManager& configurationManager, std::string_view documentKey,
                ConfigurationManager::DocumentFormat format = ConfigurationManager::PreferredDocumentFormat)
        : configurationManager_(configurationManager), documentKey_(""), documentFormat_(format)    
    {
        documentKey_ = std::string(ConfigurationManager::stripExtension(documentKey));

        typedDocumentKey_ = ConfigurationManager::withExtension(documentKey_, format);
        alternateDocumentKey_ = ConfigurationManager::withExtension(
            documentKey_, ConfigurationManager::alternateDocumentFormatForFormat(format));
    }

    std::optional<TDocument> read() const
    {
        ConfigDocument documentData = {};
        if (configurationManager_.exists(typedDocumentKey_))
        {
            documentData = configurationManager_.readDocument(typedDocumentKey_);
            return deserialize(documentData, documentFormat_);
        }
        else if (configurationManager_.exists(alternateDocumentKey_))
        {
            documentData = configurationManager_.readDocument(alternateDocumentKey_);
            return deserialize(documentData, ConfigurationManager::alternateDocumentFormatForFormat(documentFormat_));
        }
        else
        {
            return std::nullopt;
        }
    }

    bool write(const TDocument& document) const
    {
        auto data = serialize(document, documentFormat_);
        if (!data.has_value())
        {
            return false;
        }

        if (!configurationManager_.writeDocument(typedDocumentKey_, *data))
        {
            return false;
        }

        configurationManager_.removeDocument(alternateDocumentKey_);
        configurationManager_.removeDocument(documentKey_);
        return true;
    }

    bool remove() const
    {
        bool result = false;
        result = result || configurationManager_.removeDocument(typedDocumentKey_);
        result = result || configurationManager_.removeDocument(alternateDocumentKey_);
        result = result || configurationManager_.removeDocument(documentKey_);
        return result;
    }

  private:
    ConfigurationManager& configurationManager_;
    std::string documentKey_;
    std::string typedDocumentKey_;
    std::string alternateDocumentKey_;
    ConfigurationManager::DocumentFormat documentFormat_;
    static std::optional<TDocument> deserialize(const ConfigDocument& documentData,
                                                ConfigurationManager::DocumentFormat format)
    {
        if (!documentData.exists || documentData.content.empty())
        {
            return std::nullopt;
        }
        JsonDocument jsonDoc;
        if (format == ConfigurationManager::DocumentFormat::Json)
        {
            DeserializationError error = deserializeJson(jsonDoc, documentData.content);
            if (error)
            {
                return std::nullopt;
            }
        }
        else if (format == ConfigurationManager::DocumentFormat::MessagePack)
        {
            DeserializationError error = deserializeMsgPack(jsonDoc, documentData.content);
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
            if (!serializeJson(jsonDoc, content))
            {
                return std::nullopt;
            }
            return content;
        }
        else if (format == ConfigurationManager::DocumentFormat::MessagePack)
        {
            std::vector<uint8_t> content;
            if (!serializeMsgPack(jsonDoc, content))
            {
                return std::nullopt;
            }
            return content;
        }
        else
        {
            return std::nullopt;
        }
    }
};
} // namespace lumalink
