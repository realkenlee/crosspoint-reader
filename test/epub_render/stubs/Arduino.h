#pragma once
// Host stand-in for the Arduino core, covering just what the Epub layout
// code and its supporting libs (GfxRenderer, EpdFontFamily, SdCardFont,
// HalStorage) actually touch: String and millis().
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

class String {
  std::string s;

 public:
  String() = default;
  String(const char* c) : s(c ? c : "") {}
  explicit String(const std::string& str) : s(str) {}
  String(char c) : s(1, c) {}
  String(int n) : s(std::to_string(n)) {}
  String(unsigned int n) : s(std::to_string(n)) {}
  String(long n) : s(std::to_string(n)) {}

  const char* c_str() const { return s.c_str(); }
  size_t length() const { return s.length(); }
  bool isEmpty() const { return s.empty(); }
  char operator[](size_t i) const { return s[i]; }
  String operator+(const String& other) const { return String(s + other.s); }
  String& operator+=(const String& other) {
    s += other.s;
    return *this;
  }
  bool operator==(const String& other) const { return s == other.s; }
  bool operator==(const char* other) const { return s == other; }
  void replace(const String& from, const String& to) {
    size_t pos = 0;
    while ((pos = s.find(from.s, pos)) != std::string::npos) {
      s.replace(pos, from.s.length(), to.s);
      pos += to.s.length();
    }
  }
  int indexOf(char c) const {
    auto pos = s.find(c);
    return pos == std::string::npos ? -1 : static_cast<int>(pos);
  }
  int toInt() const { return atoi(s.c_str()); }
  operator std::string() const { return s; }
};

inline unsigned long millis() {
  using namespace std::chrono;
  return static_cast<unsigned long>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

inline unsigned long micros() {
  using namespace std::chrono;
  return static_cast<unsigned long>(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
}

inline void delay(unsigned long) {}

// Epub.cpp logs ESP.getFreeHeap() for diagnostics; a plausible constant is
// fine since nothing in this tool's path depends on the real value.
struct EspClass {
  uint32_t getFreeHeap() const { return 100000; }
  uint32_t getMaxAllocHeap() const { return 100000; }
  void restart() { exit(1); }
};
inline EspClass ESP;
