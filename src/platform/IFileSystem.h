#pragma once

#include <LumaLinkPlatform.h>

namespace PicoLED
{

using FileOpenMode = lumalink::platform::filesystem::FileOpenMode;
using IFile = lumalink::platform::filesystem::IFile;
using FileHandle = lumalink::platform::filesystem::FileHandle;
using IFileSystem = lumalink::platform::filesystem::IFileSystem;
using DirectoryEntry = lumalink::platform::filesystem::DirectoryEntry;
using DirectoryEntryCallback = lumalink::platform::filesystem::DirectoryEntryCallback;

} // namespace PicoLED