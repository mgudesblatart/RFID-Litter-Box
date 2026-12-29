#include "Logger.h"
#include <cstdarg>
#include <cstdio>

namespace Logger
{
    namespace
    {
        Level currentLevel = Level::INFO;

        const char *levelToString(Level level)
        {
            switch (level)
            {
            case Level::ERROR:
                return "ERR";
            case Level::WARN:
                return "WRN";
            case Level::INFO:
                return "INF";
            case Level::DEBUG:
                return "DBG";
            default:
                return "UNK";
            }
        }

        void writeLine(Level level, const char *tag, const char *message)
        {
            if (static_cast<uint8_t>(level) > static_cast<uint8_t>(currentLevel))
            {
                return;
            }
            char prefix[64];
            snprintf(prefix, sizeof(prefix), "[%lu][%s][%s] ",
                     static_cast<unsigned long>(millis()),
                     levelToString(level),
                     tag ? tag : "SYS");
            Serial.print(prefix);
            Serial.println(message ? message : "");
        }
    } // namespace

    void setLevel(Level level)
    {
        currentLevel = level;
    }

    Level getLevel()
    {
        return currentLevel;
    }

    void error(const char *tag, const char *message)
    {
        writeLine(Level::ERROR, tag, message);
    }

    void warn(const char *tag, const char *message)
    {
        writeLine(Level::WARN, tag, message);
    }

    void info(const char *tag, const char *message)
    {
        writeLine(Level::INFO, tag, message);
    }

    void debug(const char *tag, const char *message)
    {
        writeLine(Level::DEBUG, tag, message);
    }

    void logf(Level level, const char *tag, const char *fmt, ...)
    {
        if (static_cast<uint8_t>(level) > static_cast<uint8_t>(currentLevel))
        {
            return;
        }
        char buffer[192];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buffer, sizeof(buffer), fmt, args);
        va_end(args);
        writeLine(level, tag, buffer);
    }
} // namespace Logger
