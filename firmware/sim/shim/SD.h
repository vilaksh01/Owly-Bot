// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The SD card is a folder on this computer.
#pragma once
#include <Arduino.h>
#include <memory>

#define FILE_READ "r"
#define FILE_WRITE "w"
#define FILE_APPEND "a"

struct SimFile;
class File : public Stream {
  std::shared_ptr<SimFile> f;

 public:
  File() {}
  File(std::shared_ptr<SimFile> file) : f(file) {}
  operator bool() const;
  size_t write(uint8_t c) override;
  size_t write(const uint8_t* d, size_t n) override;
  int available() override;
  int read() override;
  int peek() override;
  size_t read(uint8_t* d, size_t n);
  size_t readBytes(char* d, size_t n) override { return read((uint8_t*)d, n); }
  size_t readBytesUntil(char end, char* d, size_t n);
  bool seek(size_t at);
  size_t position() const;
  size_t size() const;
  void flush();
  void close();
  bool isDirectory() const;
  File openNextFile();
  void rewindDirectory();
  const char* name() const;
  const char* path() const;
  time_t getLastWrite();
};

class SimCard {
 public:
  bool begin(int = 0, void* = nullptr, uint32_t = 0) { return true; }
  template <class A>
  bool begin(int, A&, uint32_t) { return true; }
  void end() {}
  File open(const String& path, const char* mode = FILE_READ, bool create = false);
  bool exists(const String& path);
  bool mkdir(const String& path);
  bool remove(const String& path);
  bool rmdir(const String& path);
  bool rename(const String& from, const String& to);
  int cardType() { return 3; }
  uint64_t cardSize() { return 8ULL << 30; }
  uint64_t totalBytes() { return 8ULL << 30; }
  uint64_t usedBytes() { return 1 << 20; }
};
extern SimCard SD;
