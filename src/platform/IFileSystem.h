#pragma once

#include <compat/IFileSystem.h>

namespace PicoLED
{

using FileOpenMode = HttpServerAdvanced::FileOpenMode;
using IFile = HttpServerAdvanced::IFile;
using FileHandle = HttpServerAdvanced::FileHandle;
using IFileSystem = HttpServerAdvanced::IFileSystem;
using DirectoryEntry = HttpServerAdvanced::Compat::DirectoryEntry;
using DirectoryEntryCallback = HttpServerAdvanced::Compat::DirectoryEntryCallback;

} // namespace PicoLED