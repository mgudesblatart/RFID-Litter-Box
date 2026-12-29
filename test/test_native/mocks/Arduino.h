#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#ifndef HIGH
#define HIGH 1
#endif
#ifndef LOW
#define LOW 0
#endif
#ifndef INPUT
#define INPUT 0
#endif
#ifndef OUTPUT
#define OUTPUT 1
#endif
#ifndef INPUT_PULLUP
#define INPUT_PULLUP 2
#endif
#ifndef SERIAL_8N1
#define SERIAL_8N1 0x800001c
#endif
#ifndef RTC_DATA_ATTR
#define RTC_DATA_ATTR
#endif

// Arduino String mock
class String
{
private:
    std::string data;

public:
    String() = default;
    String(const char *str) : data(str ? str : "") {}
    String(const std::string &str) : data(str) {}
    String(int num) : data(std::to_string(num)) {}
    String(unsigned int num) : data(std::to_string(num)) {}
    String(long num) : data(std::to_string(num)) {}
    String(unsigned long num) : data(std::to_string(num)) {}

    size_t length() const { return data.length(); }
    bool isEmpty() const { return data.empty(); }

    char charAt(unsigned int index) const
    {
        return (index < data.size()) ? data[index] : '\0';
    }

    char operator[](unsigned int index) const { return charAt(index); }

    int indexOf(char c, int start = 0) const
    {
        if (start < 0 || start >= static_cast<int>(data.length()))
        {
            return -1;
        }
        size_t pos = data.find(c, static_cast<size_t>(start));
        return (pos == std::string::npos) ? -1 : static_cast<int>(pos);
    }

    String substring(int start) const
    {
        if (start < 0 || start >= static_cast<int>(data.length()))
        {
            return String("");
        }
        return String(data.substr(static_cast<size_t>(start)));
    }

    String substring(int start, int end) const
    {
        if (start < 0)
        {
            start = 0;
        }
        if (end > static_cast<int>(data.length()))
        {
            end = static_cast<int>(data.length());
        }
        if (end <= start || start >= static_cast<int>(data.length()))
        {
            return String("");
        }
        return String(data.substr(static_cast<size_t>(start), static_cast<size_t>(end - start)));
    }

    void trim()
    {
        size_t first = 0;
        while (first < data.size() && std::isspace(static_cast<unsigned char>(data[first])))
        {
            ++first;
        }
        size_t last = data.size();
        while (last > first && std::isspace(static_cast<unsigned char>(data[last - 1])))
        {
            --last;
        }
        data = data.substr(first, last - first);
    }

    void toUpperCase()
    {
        for (char &ch : data)
        {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
    }

    void toLowerCase()
    {
        for (char &ch : data)
        {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
    }

    bool startsWith(const String &prefix) const
    {
        return data.compare(0, prefix.data.size(), prefix.data) == 0;
    }

    bool equalsIgnoreCase(const String &other) const
    {
        if (data.size() != other.data.size())
        {
            return false;
        }
        for (size_t i = 0; i < data.size(); ++i)
        {
            if (std::tolower(static_cast<unsigned char>(data[i])) !=
                std::tolower(static_cast<unsigned char>(other.data[i])))
            {
                return false;
            }
        }
        return true;
    }

    int toInt() const
    {
        try
        {
            return std::stoi(data);
        }
        catch (...)
        {
            return 0;
        }
    }

    String &operator+=(char c)
    {
        data.push_back(c);
        return *this;
    }

    String &operator+=(const char *str)
    {
        if (str)
        {
            data += str;
        }
        return *this;
    }

    String &operator+=(const String &other)
    {
        data += other.data;
        return *this;
    }

    String operator+(const String &other) const { return String(data + other.data); }
    String operator+(const char *str) const { return String(data + (str ? str : "")); }

    bool operator==(const String &other) const { return data == other.data; }
    bool operator==(const char *str) const { return str && data == str; }
    bool operator!=(const String &other) const { return data != other.data; }
    bool operator!=(const char *str) const { return !(*this == str); }

    const char *c_str() const { return data.c_str(); }
};

// Mock Serial / HardwareSerial
class HardwareSerial
{
public:
    explicit HardwareSerial(int uartNum = 0) : uartNumber(uartNum) {}

    void begin(unsigned long baud, uint32_t config = SERIAL_8N1, int8_t rxPin = -1, int8_t txPin = -1)
    {
        baudRate = baud;
        serialConfig = config;
        rx = rxPin;
        tx = txPin;
        begun = true;
    }

    void end() { begun = false; }

    int available() const { return static_cast<int>(rxBuffer.size()); }

    int read()
    {
        if (rxBuffer.empty())
        {
            return -1;
        }
        uint8_t byte = rxBuffer.front();
        rxBuffer.pop_front();
        return static_cast<int>(byte);
    }

    size_t print(const char *str)
    {
        if (!str)
        {
            return 0;
        }
        txOutput += str;
        return std::strlen(str);
    }

    size_t print(const String &str) { return print(str.c_str()); }
    size_t print(int num) { return print(std::to_string(num).c_str()); }
    size_t print(unsigned int num) { return print(std::to_string(num).c_str()); }
    size_t print(long num) { return print(std::to_string(num).c_str()); }
    size_t print(unsigned long num) { return print(std::to_string(num).c_str()); }

    size_t println(const char *str = "")
    {
        size_t n = print(str);
        txOutput += "\n";
        return n + 1;
    }

    size_t println(const String &str) { return println(str.c_str()); }
    size_t println(int num) { return println(std::to_string(num).c_str()); }
    size_t println(unsigned int num) { return println(std::to_string(num).c_str()); }
    size_t println(long num) { return println(std::to_string(num).c_str()); }
    size_t println(unsigned long num) { return println(std::to_string(num).c_str()); }

    // Test inspection & injection helpers
    void injectRxBytes(const uint8_t *bytes, size_t len)
    {
        for (size_t i = 0; i < len; ++i)
        {
            rxBuffer.push_back(bytes[i]);
        }
    }

    void injectRxString(const std::string &text)
    {
        for (char c : text)
        {
            rxBuffer.push_back(static_cast<uint8_t>(c));
        }
    }

    void clearRx() { rxBuffer.clear(); }
    void clearTx() { txOutput.clear(); }
    const std::string &getTxOutput() const { return txOutput; }

    bool isBegun() const { return begun; }
    unsigned long getBaudRate() const { return baudRate; }
    int8_t getRxPin() const { return rx; }
    int8_t getTxPin() const { return tx; }
    int getUartNumber() const { return uartNumber; }

    void reset()
    {
        begun = false;
        baudRate = 0;
        serialConfig = SERIAL_8N1;
        rx = -1;
        tx = -1;
        rxBuffer.clear();
        txOutput.clear();
    }

private:
    int uartNumber = 0;
    bool begun = false;
    unsigned long baudRate = 0;
    uint32_t serialConfig = SERIAL_8N1;
    int8_t rx = -1;
    int8_t tx = -1;
    std::deque<uint8_t> rxBuffer;
    std::string txOutput;
};

using Stream = HardwareSerial;

extern HardwareSerial Serial;

// Hardware event log & state controller for unit tests
namespace MockHardware
{
    enum class EventType
    {
        PIN_MODE,
        DIGITAL_WRITE,
        SERVO_ATTACH,
        SERVO_WRITE,
        SERVO_DETACH,
        DELAY_MS,
        DELAY_US,
        LIGHT_SLEEP,
        DEEP_SLEEP
    };

    struct Event
    {
        EventType type;
        int pin;
        int value;
        unsigned long timestampMs;
    };

    void reset();

    // Time control
    void setMillis(unsigned long ms);
    void advanceMillis(unsigned long ms);
    void setMicros(unsigned long us);
    void advanceMicros(unsigned long us);

    // GPIO inspection & input injection
    int getPinMode(int pin);
    int getPinValue(int pin);
    void setInputPin(int pin, int value);

    // ADC injection (supports fixed value or IR-LED-state-dependent ambient/pulsed pair)
    void setAnalogReadValue(int pin, int value);
    void setIrAdcModel(int adcPin, int irLedPin, int ambientValue, int pulsedValue);
    void clearIrAdcModel();

    // Event log inspection
    void recordEvent(EventType type, int pin, int value);
    const std::vector<Event> &getEvents();
    void clearEvents();
} // namespace MockHardware

// Standard Arduino API
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t val);
int digitalRead(uint8_t pin);
int analogRead(uint8_t pin);
void delay(unsigned long ms);
void delayMicroseconds(unsigned int us);
unsigned long millis();
unsigned long micros();

inline long map(long x, long in_min, long in_max, long out_min, long out_max)
{
    return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

template <typename T>
inline T constrain(T amt, T low, T high)
{
    return (amt < low) ? low : (amt > high) ? high : amt;
}
