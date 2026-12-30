// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/update/update_seal.h"

#include <string.h>

#include <algorithm>
#include <string>

#include "test/check.h"

static std::string program;
static bool toProgram(const uint8_t* data, size_t len) {
  program.append((const char*)data, len);
  return true;
}
static bool turnDown(const uint8_t*, size_t) { return false; }

// Whatever sizes the pieces of an update come in, the program and its seal come apart in the same place.
TEST(updateSeals) {
  std::string body;
  for (int i = 0; i < 1000; i++) body += (char)(i * 7);
  const std::string mark = "OWLYSIG1", signature(64, 'S');
  const struct {
    std::string file, wanted;
    bool sealed;
  } files[] = {{body + mark + signature, body, true},
               {body, body, false},
               {body + "OWLYSIG2" + signature, body + "OWLYSIG2" + signature, false},
               {body + mark + signature + "x", body + mark + signature + "x", false},
               {mark + signature + body, mark + signature + body, false},
               {mark + signature, "", true},
               {"short", "short", false},
               {"", "", false}};
  for (const auto& f : files)
    for (size_t piece : {1, 7, 71, 72, 73, 500, 2048}) {
      UpdateSeal seal;
      seal.start();
      program.clear();
      bool sealed = !f.sealed;
      for (size_t at = 0; at < f.file.size(); at += piece)
        CHECK(seal.feed((const uint8_t*)f.file.data() + at, std::min(piece, f.file.size() - at), toProgram));
      CHECK(seal.finish(toProgram, sealed));
      CHECK(sealed == f.sealed && program == f.wanted);
      if (sealed) CHECK(memcmp(seal.signature(), signature.data(), 64) == 0);
    }
  UpdateSeal seal;
  bool sealed;
  seal.start();
  CHECK(!seal.feed((const uint8_t*)body.data(), body.size(), turnDown));
  seal.start();
  CHECK(seal.feed((const uint8_t*)body.data(), 10, turnDown) && !seal.finish(turnDown, sealed));
}
