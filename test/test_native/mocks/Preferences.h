#pragma once
#include "Arduino.h"
#include <cstdint>
#include <map>
#include <string>

// In-memory NVS Preferences mock (persists across Preferences instances until reset)
class Preferences
{
public:
    static std::map<std::string, std::map<std::string, std::string>> &storage()
    {
        static std::map<std::string, std::map<std::string, std::string>> store;
        return store;
    }

    static void resetAll()
    {
        storage().clear();
    }

    bool begin(const char *name, bool readOnly = false)
    {
        if (!name || name[0] == '\0')
        {
            return false;
        }
        _namespace = name;
        _readOnly = readOnly;
        _opened = true;
        return true;
    }

    void end()
    {
        _opened = false;
    }

    bool clear()
    {
        if (!_opened || _readOnly)
        {
            return false;
        }
        storage()[_namespace].clear();
        return true;
    }

    bool remove(const char *key)
    {
        if (!_opened || _readOnly || !key)
        {
            return false;
        }
        return storage()[_namespace].erase(key) > 0;
    }

    bool isKey(const char *key) const
    {
        if (!_opened || !key)
        {
            return false;
        }
        auto nsIt = storage().find(_namespace);
        if (nsIt == storage().end())
        {
            return false;
        }
        return nsIt->second.find(key) != nsIt->second.end();
    }

    size_t putUChar(const char *key, uint8_t value)
    {
        if (!_opened || _readOnly || !key)
        {
            return 0;
        }
        storage()[_namespace][key] = std::to_string(value);
        return sizeof(uint8_t);
    }

    uint8_t getUChar(const char *key, uint8_t defaultValue = 0) const
    {
        std::string raw;
        if (!readRaw(key, raw))
        {
            return defaultValue;
        }
        return static_cast<uint8_t>(std::stoul(raw));
    }

    size_t putUShort(const char *key, uint16_t value)
    {
        if (!_opened || _readOnly || !key)
        {
            return 0;
        }
        storage()[_namespace][key] = std::to_string(value);
        return sizeof(uint16_t);
    }

    uint16_t getUShort(const char *key, uint16_t defaultValue = 0) const
    {
        std::string raw;
        if (!readRaw(key, raw))
        {
            return defaultValue;
        }
        return static_cast<uint16_t>(std::stoul(raw));
    }

    size_t putUInt(const char *key, uint32_t value)
    {
        if (!_opened || _readOnly || !key)
        {
            return 0;
        }
        storage()[_namespace][key] = std::to_string(value);
        return sizeof(uint32_t);
    }

    uint32_t getUInt(const char *key, uint32_t defaultValue = 0) const
    {
        std::string raw;
        if (!readRaw(key, raw))
        {
            return defaultValue;
        }
        return static_cast<uint32_t>(std::stoul(raw));
    }

    size_t putString(const char *key, const char *value)
    {
        if (!_opened || _readOnly || !key || !value)
        {
            return 0;
        }
        storage()[_namespace][key] = value;
        return std::strlen(value);
    }

    size_t putString(const char *key, const String &value)
    {
        return putString(key, value.c_str());
    }

    String getString(const char *key, const String &defaultValue = String("")) const
    {
        std::string raw;
        if (!readRaw(key, raw))
        {
            return defaultValue;
        }
        return String(raw);
    }

private:
    bool readRaw(const char *key, std::string &out) const
    {
        if (!_opened || !key)
        {
            return false;
        }
        auto nsIt = storage().find(_namespace);
        if (nsIt == storage().end())
        {
            return false;
        }
        auto it = nsIt->second.find(key);
        if (it == nsIt->second.end())
        {
            return false;
        }
        out = it->second;
        return true;
    }

    std::string _namespace;
    bool _readOnly = false;
    bool _opened = false;
};
