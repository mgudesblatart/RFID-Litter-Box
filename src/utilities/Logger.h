#pragma once
#include <Arduino.h>
#include <cstdint>

namespace Logger
{
    enum class Level : uint8_t
    {
        ERROR = 0,
        WARN = 1,
        INFO = 2,
        DEBUG = 3
    };

    void setLevel(Level level);
    Level getLevel();

    void error(const char *tag, const char *message);
    void warn(const char *tag, const char *message);
    void info(const char *tag, const char *message);
    void debug(const char *tag, const char *message);

    void logf(Level level, const char *tag, const char *fmt, ...);
} // namespace Logger
