// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The file that keeps your settings on the card: which of them are in it, and how they are written. Reading and writing the
// device's own storage is in services/backup.cpp.
//
// "OWLYSAVE", the format (1 byte), then for each setting its name ("owly/cfg") and its bytes, each after its length (1 and 2
// bytes, low byte first), and last the CRC-32 of all that. A name this version does not know is passed over.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <map>
#include <string>

enum class SavedAs : uint8_t { Bytes, Text, Number };  // how the device's storage holds it; a number is one byte

struct SavedPlace {
  const char* space;
  const char* key;
  SavedAs as;
};

// Everything a backup holds. Wi-Fi passwords, pairings and what belongs to one device (its battery, its number) are not in the
// list, so they neither reach the card nor come back from it.
extern const SavedPlace SAVED_PLACES[];
extern const int SAVED_PLACE_COUNT;

using Backup = std::map<std::string, std::string>;  // "space/key" and its bytes

std::string backupName(const SavedPlace& place);
std::string backupWrite(const Backup& backup);
bool backupRead(const std::string& file, Backup& backup);  // false, and nothing in it, if the file is not whole
