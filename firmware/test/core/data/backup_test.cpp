// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/backup.h"

#include <string>

#include "test/check.h"

static Backup some() {
  Backup backup;
  backup["owly/cfg"] = std::string("\x02\x00\x01", 3);
  backup["owlynet/tz"] = "330";
  backup["owlylists/todo"] = std::string(3000, 'x');
  backup["owlymode/object"] = "\x04";
  return backup;
}

TEST(aBackupComesBackAsItWas) {
  Backup back;
  CHECK(backupRead(backupWrite(some()), back) && back == some());
  CHECK(backupRead(backupWrite(Backup()), back) && back.empty());
}

TEST(aBackupHoldsNoPasswordsAndNoPairings) {
  for (int i = 0; i < SAVED_PLACE_COUNT; i++) {
    std::string name = backupName(SAVED_PLACES[i]);
    CHECK(name == "owlynet/tz" || name.find("net") == std::string::npos);
    CHECK(name.find("bond") == std::string::npos);
    CHECK(name.size() < 256);
  }
  Backup more = some(), back;
  more["owlynet/nets"] = "[[\"Home\",\"secret\"]]";
  std::string file = backupWrite(more);
  CHECK(file.find("secret") == std::string::npos);
  CHECK(backupRead(file, back) && back == some());
}

// Every byte changed, and the file cut at every length.
TEST(aDamagedBackupIsRefused) {
  Backup backup = some(), back;
  backup["owlylists/todo"] = "milk";
  std::string file = backupWrite(backup);
  for (size_t i = 0; i < file.size(); i++) {
    std::string wrong = file;
    wrong[i] ^= 0x10;
    CHECK(!backupRead(wrong, back) && back.empty());
    CHECK(!backupRead(file.substr(0, i), back) && back.empty());
  }
  CHECK(!backupRead(file + "x", back));
}

static std::string sealed(std::string body) {  // with the right sum, as a file made to do harm would have
  body = "OWLYSAVE\x01" + body;
  uint32_t crc = 0xFFFFFFFF;
  for (char c : body) {
    crc ^= (uint8_t)c;
    for (int bit = 0; bit < 8; bit++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
  }
  for (int i = 0; i < 4; i++) body += (char)(~crc >> i * 8 & 255);
  return body;
}

TEST(aBackupMadeToDoHarmIsReadSafely) {
  Backup back;
  CHECK(!backupRead(sealed("\xFFowly"), back));                                                    // a name past the end
  CHECK(!backupRead(sealed(std::string("\x08") + "owly/cfg" + "\xFF\xFF" + "ab"), back));          // data past the end
  CHECK(!backupRead(sealed(std::string("\x08") + "owly/cfg"), back));                              // no length
  CHECK(backupRead(sealed(std::string("\x0C") + "owlynet/nets" + std::string("\x01\x00z", 3)), back) && back.empty());
  CHECK(backupRead(sealed(std::string("\x0F") + "owlymode/object" + std::string("\x00\x00", 2)), back) && back.empty());
  testSeed(5);
  for (int i = 0; i < 20000; i++) {
    std::string body;
    for (int n = testRandom() % 40; n > 0; n--) body += (char)(testRandom() % 3 ? testRandom() % 12 : testRandom() % 256);
    backupRead(sealed(body), back);
  }
}
