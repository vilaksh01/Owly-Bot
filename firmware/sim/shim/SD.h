// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <FS.h>

class SimCard : public FS {
 public:
  SimCard() : FS(nullptr) {}
  template <class Wires>
  bool begin(int, Wires&, uint32_t) { return true; }
  void end() {}
  int cardType() { return 3; }
  uint64_t cardSize() { return 8ULL << 30; }
  uint64_t totalBytes() { return 8ULL << 30; }
  uint64_t usedBytes() { return 1 << 20; }
};
extern SimCard SD;
