#pragma once
// Host stand-in for Arduino's Print.h — enough of the real API for
// HalFile/HalFile-derived code that only ever writes bytes on this tool's
// path (reading, not writing, is the actual use case).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t b) = 0;
  virtual size_t write(const uint8_t* buffer, size_t size) {
    size_t n = 0;
    for (size_t i = 0; i < size; i++) n += write(buffer[i]);
    return n;
  }
  size_t write(const char* str) { return str ? write(reinterpret_cast<const uint8_t*>(str), strlen(str)) : 0; }
  size_t print(const char* s) { return write(s); }
  size_t print(const std::string& s) { return write(s.c_str()); }
  size_t print(int n) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", n);
    return write(buf);
  }
  size_t println() { return write("\n"); }
  size_t println(const char* s) { return print(s) + println(); }
};
