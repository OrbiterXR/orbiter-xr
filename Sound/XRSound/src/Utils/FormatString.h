// ==============================================================
// Copyright (c) 2026 Douglas Beachy and contributors
// Licensed under the MIT License
// ==============================================================

#pragma once

#include <cstdio>
#include <string>

namespace XRSoundFormatDetail
{
template <typename... Args>
inline std::string FormatUnchecked(const char *pFormat, Args&&... args)
{
    const int length = std::snprintf(nullptr, 0, pFormat, args...);

    std::string result;
    if (length < 0)
    {
        result = "<message could not be formatted> format string: ";
        result += (pFormat ? pFormat : "<null>");
    }
    else if (length > 0)
    {
        result.resize(static_cast<size_t>(length) + 1);
        std::snprintf(result.data(), result.size(), pFormat, args...);
        result.resize(static_cast<size_t>(length));
    }
    return result;
}
}

// Keep MSVC's printf argument checks while formatting through a variadic helper.
#define XRSOUND_FORMAT(...) (static_cast<void>(sizeof(snprintf(nullptr, 0, __VA_ARGS__))), XRSoundFormatDetail::FormatUnchecked(__VA_ARGS__))
