/**
 * @file Arduino.h
 * @brief 主机侧单元测试用的最小 Arduino 桩（仅覆盖被测模块用到的接口）
 */
#ifndef HOST_STUB_ARDUINO_H
#define HOST_STUB_ARDUINO_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

using std::size_t;

// MinGW 默认不声明 gmtime_r；测试是单线程，用 gmtime + 拷贝即可
#ifdef _WIN32
static inline struct tm *gmtime_r(const time_t *t, struct tm *out)
{
    struct tm *tmp = std::gmtime(t);
    if (tmp == nullptr) return nullptr;
    *out = *tmp;
    return out;
}
#endif

class HostSerial {
public:
    void print(const char *s) { if (s != nullptr) std::fputs(s, stdout); }
    void print(char c) { std::fputc(c, stdout); }
    void print(int v) { std::printf("%d", v); }
    void print(unsigned int v) { std::printf("%u", v); }
    void print(long v) { std::printf("%ld", v); }
    void print(unsigned long v) { std::printf("%lu", v); }
    void println() { std::fputc('\n', stdout); }
    template <typename T> void println(T v) { print(v); println(); }
    size_t write(const uint8_t *data, size_t len) { return std::fwrite(data, 1, len, stdout); }
};

extern HostSerial Serial;

inline unsigned long millis() { return 0; }
inline void configTime(long, int, const char *, const char *) {}

#endif // HOST_STUB_ARDUINO_H
