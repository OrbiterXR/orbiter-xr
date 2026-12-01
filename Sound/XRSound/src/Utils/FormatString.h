// ==============================================================
// Copyright (c) 2026 Douglas Beachy and contributors
// Licensed under the MIT License
// ==============================================================

#pragma once

#include <cstdarg>
#include <cstdio>
#include <string>

inline std::string FormatStringUnchecked(const char *pFormat, ...)
{
    va_list args;
    va_start(args, pFormat);
    va_list argsCopy;
    va_copy(argsCopy, args);    // sizing consumes its copy; keep args for formatting
    const int length = vsnprintf(nullptr, 0, pFormat, argsCopy);
    va_end(argsCopy);

    std::string result;
    if (length < 0)
    {
        result = "<message could not be formatted> format string: ";
        result += (pFormat ? pFormat : "<null>");
    }
    else if (length > 0)
    {
        result.resize(static_cast<size_t>(length) + 1);
        vsnprintf(result.data(), result.size(), pFormat, args);
        result.resize(static_cast<size_t>(length));
    }
    va_end(args);
    return result;
}

// Keep MSVC's printf argument checks while formatting through a variadic helper.
#define FormatString(...) (static_cast<void>(sizeof(snprintf(nullptr, 0, __VA_ARGS__))), FormatStringUnchecked(__VA_ARGS__))
