// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The part of Arduino that Owly uses, on a computer, for the emulator.
#pragma once
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <string>
#include <type_traits>

using std::max;
using std::min;
typedef uint8_t byte;
typedef bool boolean;

#define PI 3.1415926535897932
#define IRAM_ATTR
#define DRAM_ATTR
#define RTC_NOINIT_ATTR
#define PROGMEM
#define F(s) (s)
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))
#define HEX 16
#define DEC 10

#include "freertos.h"
#include "esp_system.h"

uint32_t simMillis();
void simDelay(uint32_t ms);
inline uint32_t millis() { return simMillis(); }
inline uint32_t micros() { return simMillis() * 1000; }
inline void delay(uint32_t ms) { simDelay(ms); }
inline void yield() {}
inline long random(long limit) { return limit > 0 ? ::random() % limit : 0; }
inline long random(long lo, long hi) { return lo + random(hi - lo); }
inline void randomSeed(unsigned long seed) { srandom(seed); }
inline uint32_t esp_random() { return (uint32_t)::random() ^ (uint32_t)::random() << 16; }
inline long map(long x, long a, long b, long c, long d) { return b == a ? c : (x - a) * (d - c) / (b - a) + c; }

inline size_t strlcpy(char* to, const char* from, size_t size) {
  size_t n = strlen(from);
  if (size) {
    size_t c = n < size - 1 ? n : size - 1;
    memcpy(to, from, c);
    to[c] = 0;
  }
  return n;
}

class String {
 public:
  std::string s;
  String() {}
  String(const char* c) : s(c ? c : "") {}
  String(const std::string& c) : s(c) {}
  String(char c) : s(1, c) {}
  template <class T, typename std::enable_if<std::is_integral<T>::value && !std::is_same<T, char>::value, int>::type = 0>
  String(T v, int base = 10) {
    number((long long)v, base);
  }
  template <class T, typename std::enable_if<std::is_floating_point<T>::value, int>::type = 0>
  String(T v, int places = 2) {
    real(v, places);
  }

  unsigned length() const { return s.size(); }
  const char* c_str() const { return s.c_str(); }
  bool isEmpty() const { return s.empty(); }
  void reserve(unsigned n) { s.reserve(n); }
  char operator[](unsigned i) const { return i < s.size() ? s[i] : 0; }
  char& operator[](unsigned i) { return s[i]; }
  char charAt(unsigned i) const { return (*this)[i]; }
  void setCharAt(unsigned i, char c) { if (i < s.size()) s[i] = c; }
  const char* begin() const { return s.c_str(); }
  const char* end() const { return s.c_str() + s.size(); }

  bool concat(const String& o) { s += o.s; return true; }
  bool concat(const char* o) { if (o) s += o; return true; }
  bool concat(const char* o, unsigned n) { s.append(o, n); return true; }
  bool concat(char c) { s += c; return true; }
  String& operator+=(const String& o) { s += o.s; return *this; }
  String& operator+=(const char* o) { concat(o); return *this; }
  String& operator+=(char c) { s += c; return *this; }
  String& operator+=(int v) { return *this += String(v); }
  String& operator+=(unsigned v) { return *this += String(v); }
  String& operator+=(long v) { return *this += String(v); }
  String& operator+=(unsigned long v) { return *this += String(v); }

  bool operator==(const String& o) const { return s == o.s; }
  bool operator==(const char* o) const { return o && s == o; }
  bool operator!=(const String& o) const { return s != o.s; }
  bool operator!=(const char* o) const { return !(*this == o); }
  bool operator<(const String& o) const { return s < o.s; }
  bool operator>(const String& o) const { return s > o.s; }
  bool equals(const String& o) const { return s == o.s; }
  bool equalsIgnoreCase(const String& o) const { return !strcasecmp(s.c_str(), o.s.c_str()); }
  int compareTo(const String& o) const { return s.compare(o.s); }

  bool startsWith(const String& p) const { return s.rfind(p.s, 0) == 0; }
  bool endsWith(const String& p) const { return s.size() >= p.s.size() && !s.compare(s.size() - p.s.size(), p.s.size(), p.s); }
  int indexOf(char c, unsigned from = 0) const { auto p = s.find(c, from); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(const String& t, unsigned from = 0) const { auto p = s.find(t.s, from); return p == std::string::npos ? -1 : (int)p; }
  int lastIndexOf(char c) const { auto p = s.rfind(c); return p == std::string::npos ? -1 : (int)p; }
  int lastIndexOf(char c, unsigned from) const { auto p = s.rfind(c, from); return p == std::string::npos ? -1 : (int)p; }
  int lastIndexOf(const String& t) const { auto p = s.rfind(t.s); return p == std::string::npos ? -1 : (int)p; }
  String substring(unsigned a) const { return a < s.size() ? String(s.substr(a)) : String(); }
  String substring(unsigned a, unsigned b) const {
    if (a > b) std::swap(a, b);
    return a < s.size() ? String(s.substr(a, b - a)) : String();
  }
  void remove(unsigned at) { if (at < s.size()) s.erase(at); }
  void remove(unsigned at, unsigned n) { if (at < s.size()) s.erase(at, n); }
  void replace(const String& a, const String& b) {
    for (size_t p = 0; a.s.size() && (p = s.find(a.s, p)) != std::string::npos; p += b.s.size()) s.replace(p, a.s.size(), b.s);
  }
  void trim() {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    s = a == std::string::npos ? "" : s.substr(a, b - a + 1);
  }
  void toLowerCase() { for (char& c : s) c = tolower((unsigned char)c); }
  void toUpperCase() { for (char& c : s) c = toupper((unsigned char)c); }
  long toInt() const { return atol(s.c_str()); }
  float toFloat() const { return atof(s.c_str()); }
  void toCharArray(char* out, unsigned n) const { strlcpy(out, s.c_str(), n); }
  // What ArduinoJson needs to write into a String.
  size_t write(uint8_t c) { s += (char)c; return 1; }
  size_t write(const uint8_t* d, size_t n) { s.append((const char*)d, n); return n; }

 private:
  void number(long long v, int base) {
    char b[72];
    if (base == 16) snprintf(b, sizeof(b), "%llx", v);
    else snprintf(b, sizeof(b), "%lld", v);
    s = b;
  }
  void real(double v, unsigned places) {
    char b[64];
    snprintf(b, sizeof(b), "%.*f", (int)places, v);
    s = b;
  }
};

inline String operator+(const String& a, const String& b) { return String(a.s + b.s); }
inline String operator+(const String& a, const char* b) { return String(a.s + (b ? b : "")); }
inline String operator+(const char* a, const String& b) { return String((a ? a : "") + b.s); }
inline String operator+(const String& a, char b) { return String(a.s + b); }
inline String operator+(const String& a, int b) { return a + String(b); }
inline String operator+(const String& a, unsigned b) { return a + String(b); }
inline String operator+(const String& a, long b) { return a + String(b); }
inline String operator+(const String& a, unsigned long b) { return a + String(b); }
inline bool operator==(const char* a, const String& b) { return b == a; }
inline bool operator!=(const char* a, const String& b) { return !(b == a); }

class Print {
 public:
  virtual size_t write(uint8_t c) { return fwrite(&c, 1, 1, stderr); }
  virtual size_t write(const uint8_t* d, size_t n) {
    size_t i = 0;
    for (; i < n; i++) write(d[i]);
    return i;
  }
  size_t print(const String& s) { return write((const uint8_t*)s.c_str(), s.length()); }
  size_t print(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t print(int v) { return print(String(v)); }
  size_t print(unsigned long v) { return print(String(v)); }
  size_t println(const String& s) { return print(s) + print("\n"); }
  size_t println(const char* s = "") { return print(s) + print("\n"); }
  size_t println(int v) { return print(v) + print("\n"); }
  size_t printf(const char* format, ...) __attribute__((format(printf, 2, 3))) {
    char b[1024];
    va_list a;
    va_start(a, format);
    vsnprintf(b, sizeof(b), format, a);
    va_end(a);
    return print(b);
  }
  virtual ~Print() {}
};

class Stream : public Print {
 public:
  virtual int available() { return 0; }
  virtual int read() { return -1; }
  virtual int peek() { return -1; }
  virtual size_t readBytes(char*, size_t) { return 0; }
  String readStringUntil(char) { return String(); }
  void flush() {}
};

struct SimSerial : public Stream {
  void begin(long) {}
  operator bool() const { return true; }
  int available() override;
  int read() override;
};
extern SimSerial Serial;

struct SimEsp {
  uint32_t getFreeHeap() { return 150000; }
  uint32_t getFreePsram() { return 4000000; }
  uint32_t getPsramSize() { return 8388608; }
  uint32_t getHeapSize() { return 327680; }
  uint32_t getFlashChipSize() { return 16777216; }
  uint32_t getSketchSize() { return 4931057; }
  uint32_t getFreeSketchSpace() { return 6553600; }
  uint64_t getEfuseMac() { return 0x5137000000000000ULL; }
  const char* getChipModel() { return "Emulator"; }
  uint32_t getCpuFreqMHz() { return 240; }
  uint8_t getChipCores() { return 2; }
  uint8_t getChipRevision() { return 3; }
  const char* getSdkVersion() { return "emulator"; }
  void restart();
};
extern SimEsp ESP;

#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_SPIRAM 2
#define MALLOC_CAP_8BIT 4
#define MALLOC_CAP_DMA 8
inline void* heap_caps_malloc(size_t n, int) { return malloc(n); }
inline void* heap_caps_calloc(size_t n, size_t s, int) { return calloc(n, s); }
inline void* heap_caps_realloc(void* p, size_t n, int) { return realloc(p, n); }
inline void heap_caps_free(void* p) { free(p); }
inline size_t heap_caps_get_free_size(int) { return 4000000; }
inline size_t heap_caps_get_largest_free_block(int) { return 2000000; }
inline void* ps_malloc(size_t n) { return malloc(n); }
inline void* ps_realloc(void* p, size_t n) { return realloc(p, n); }
inline void* ps_calloc(size_t n, size_t s) { return calloc(n, s); }
inline uint32_t getCpuFrequencyMhz() { return 240; }
inline void disableLoopWDT() {}
inline void enableLoopWDT() {}
inline void feedLoopWDT() {}
inline bool setCpuFrequencyMhz(uint32_t) { return true; }
inline void esp_restart() { ESP.restart(); }
inline int esp_register_shutdown_handler(void (*)()) { return 0; }
inline void heap_caps_malloc_extmem_enable(size_t) {}
inline void esp_fill_random(void* p, size_t n) { for (size_t i = 0; i < n; i++) ((uint8_t*)p)[i] = ::random(); }
