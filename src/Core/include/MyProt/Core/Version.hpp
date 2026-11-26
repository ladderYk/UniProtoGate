// src/Core/include/MyProt/Core/Version.hpp
// Release version - the single source of truth for both build systems.
//
// MyProt.sln (MSBuild/v140) compiles this header directly; the top-level
// CMakeLists.txt parses the macros below at configure time. Never duplicate
// the version in project files, CI or packaging scripts: bump it here, then
// run scripts\package-windows.ps1 / scripts/package-linux.sh.
//
// MYPROT_VERSION_SUFFIX carries the pre-release tag ("-rc.1") and is empty for
// a GA release. It is appended verbatim to the numeric version, so keep the
// leading hyphen when non-empty.

#pragma once

#define MYPROT_VERSION_MAJOR 2
#define MYPROT_VERSION_MINOR 1
#define MYPROT_VERSION_PATCH 0
#define MYPROT_VERSION_SUFFIX "-rc.1"

#define MYPROT_VERSION_STRINGIFY_(x) #x
#define MYPROT_VERSION_STRINGIFY(x) MYPROT_VERSION_STRINGIFY_(x)

// "2.1.0" - numeric part only (project() / file names that reject a suffix)
#define MYPROT_VERSION_NUMERIC                     \
    MYPROT_VERSION_STRINGIFY(MYPROT_VERSION_MAJOR) \
    "." MYPROT_VERSION_STRINGIFY(MYPROT_VERSION_MINOR) \
    "." MYPROT_VERSION_STRINGIFY(MYPROT_VERSION_PATCH)

// "2.1.0-rc.1" - full release string shown by --version and /health
#define MYPROT_VERSION_STRING MYPROT_VERSION_NUMERIC MYPROT_VERSION_SUFFIX

namespace MyProt {
namespace Core {

/// Full release string, e.g. "2.1.0-rc.1".
inline const char* VersionString() { return MYPROT_VERSION_STRING; }

/// Numeric part only, e.g. "2.1.0".
inline const char* VersionNumeric() { return MYPROT_VERSION_NUMERIC; }

}} // namespace MyProt::Core