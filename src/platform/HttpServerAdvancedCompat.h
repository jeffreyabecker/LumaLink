#pragma once

#include <HttpServerAdvanced.h>
#include <httpadv/v1/staticfiles/StaticFilesBuilder.h>
#include <httpadv/v1/websocket/WebSocketCallbacks.h>
#include <httpadv/v1/websocket/WebSocketContext.h>
#include <httpadv/v1/websocket/WebSocketUpgradeHandler.h>

namespace HttpServerAdvanced
{

namespace transport = httpadv::v1::transport;
namespace util = httpadv::v1::util;
namespace core = httpadv::v1::core;
namespace handlers = httpadv::v1::handlers;
namespace response = httpadv::v1::response;
namespace server = httpadv::v1::server;
namespace staticfiles = httpadv::v1::staticfiles;
namespace websocket = httpadv::v1::websocket;

using transport::AvailableBytes;
using transport::AvailableResult;
using transport::DirectoryEntry;
using transport::DirectoryEntryCallback;
using transport::ExhaustedResult;
using transport::FileHandle;
using transport::FileOpenMode;
using transport::IByteChannel;
using transport::IByteSink;
using transport::IByteSource;
using transport::IClient;
using transport::IFile;
using transport::IFileSystem;
using transport::IPeer;
using transport::IServer;
using transport::ITransportFactory;
using transport::LegacyAvailableFromResult;
using transport::TemporarilyUnavailableResult;

using util::span;

using core::HttpContext;
using core::HttpStatus;

using handlers::GetRequest;
using handlers::HandlerResult;
using handlers::IHttpHandler;
#if HTTPSERVER_ADVANCED_ENABLE_ARDUINO_JSON == 1
using handlers::Json;
#endif

#if HTTPSERVER_ADVANCED_ENABLE_ARDUINO_JSON == 1
using response::JsonResponse;
#endif
using response::StringResponse;

using server::HttpServerBase;
template <typename THttpServer> using FriendlyWebServer = server::FriendlyWebServer<THttpServer>;
using server::WebServerConfig;

using staticfiles::StaticFiles;
using staticfiles::StaticFilesBuilder;

using websocket::WebSocketCallbacks;
using websocket::WebSocketContext;
using websocket::WebSocketUpgradeHandler;

using transport::createArduinoWiFiTransportFactory;

} // namespace HttpServerAdvanced