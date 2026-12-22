// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Settings kept in memory: every start of the emulator is a new Owly.
#pragma once
#include <Arduino.h>
#include <map>

class Preferences {
  static std::map<std::string, std::string>& all() {
    static std::map<std::string, std::string> m;
    return m;
  }
  std::string space;
  std::string key(const char* k) const { return space + "/" + k; }
  template <class T>
  size_t put(const char* k, T v) { return putBytes(k, &v, sizeof(v)); }
  template <class T>
  T get(const char* k, T otherwise) {
    T v = otherwise;
    if (getBytesLength(k) == sizeof(v)) getBytes(k, &v, sizeof(v));
    return v;
  }

 public:
  bool begin(const char* name, bool = false) { space = name; return true; }
  void end() {}
  bool clear() {
    for (auto i = all().begin(); i != all().end();) i = i->first.rfind(space + "/", 0) == 0 ? all().erase(i) : std::next(i);
    return true;
  }
  bool remove(const char* k) { return all().erase(key(k)) > 0; }
  bool isKey(const char* k) { return all().count(key(k)) > 0; }
  size_t putBytes(const char* k, const void* d, size_t n) { all()[key(k)] = std::string((const char*)d, n); return n; }
  size_t getBytesLength(const char* k) { return isKey(k) ? all()[key(k)].size() : 0; }
  size_t getBytes(const char* k, void* d, size_t n) {
    if (!isKey(k)) return 0;
    const std::string& v = all()[key(k)];
    n = v.size() < n ? v.size() : n;
    memcpy(d, v.data(), n);
    return n;
  }
  size_t putBool(const char* k, bool v) { return put(k, v); }
  bool getBool(const char* k, bool o = false) { return get(k, o); }
  size_t putUChar(const char* k, uint8_t v) { return put(k, v); }
  uint8_t getUChar(const char* k, uint8_t o = 0) { return get(k, o); }
  size_t putInt(const char* k, int32_t v) { return put(k, v); }
  int32_t getInt(const char* k, int32_t o = 0) { return get(k, o); }
  size_t putUInt(const char* k, uint32_t v) { return put(k, v); }
  uint32_t getUInt(const char* k, uint32_t o = 0) { return get(k, o); }
  size_t putString(const char* k, const String& v) { return putBytes(k, v.c_str(), v.length()); }
  String getString(const char* k, const String& o = String()) { return isKey(k) ? String(all()[key(k)]) : o; }
};
