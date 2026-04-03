#pragma once

#include "platform/HttpServerAdvancedCompat.h"

namespace PicoLED
{

using FileOpenMode = HttpServerAdvanced::FileOpenMode;
using IFile = HttpServerAdvanced::IFile;
using FileHandle = HttpServerAdvanced::FileHandle;
using IFileSystem = HttpServerAdvanced::IFileSystem;
using DirectoryEntry = HttpServerAdvanced::DirectoryEntry;
using DirectoryEntryCallback = HttpServerAdvanced::DirectoryEntryCallback;

} // namespace PicoLED