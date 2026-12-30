// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/backup.h"

const SavedPlace SAVED_PLACES[] = {
    {"owly", "cfg", SavedAs::Bytes},          {"owly", "place", SavedAs::Bytes},
    {"owly", "folders", SavedAs::Text},       {"owly", "card0", SavedAs::Bytes},
    {"owly", "card1", SavedAs::Bytes},        {"owly", "card2", SavedAs::Bytes},
    {"owly", "card3", SavedAs::Bytes},        {"owly", "card4", SavedAs::Bytes},
    {"owly", "card5", SavedAs::Bytes},        {"owly", "card6", SavedAs::Bytes},
    {"owly", "card7", SavedAs::Bytes},        {"owlynet", "tz", SavedAs::Text},
    {"owlylists", "todo", SavedAs::Bytes},    {"owlylists", "spend", SavedAs::Bytes},
    {"owlymusic", "top", SavedAs::Bytes},     {"owlyfocus", "week", SavedAs::Bytes},
    {"owlypet", "life", SavedAs::Bytes},      {"owlypet", "food", SavedAs::Bytes},
    {"owlypet", "rhythm", SavedAs::Bytes},    {"owlyfr", "met", SavedAs::Bytes},
    {"owlyclock", "alarms", SavedAs::Bytes},  {"owlymode", "object", SavedAs::Number},
    {"owlymode", "game", SavedAs::Text},
};
const int SAVED_PLACE_COUNT = sizeof(SAVED_PLACES) / sizeof(*SAVED_PLACES);

static const char HEAD[] = "OWLYSAVE\x01";
static const size_t HEAD_SIZE = sizeof(HEAD) - 1, SUM_SIZE = 4;

static uint32_t crc32(const char* data, size_t size) {
  uint32_t crc = 0xFFFFFFFF;
  for (size_t i = 0; i < size; i++) {
    crc ^= (uint8_t)data[i];
    for (int bit = 0; bit < 8; bit++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
  }
  return ~crc;
}

static const SavedPlace* placeOf(const std::string& name) {
  for (const SavedPlace* place = SAVED_PLACES; place < SAVED_PLACES + SAVED_PLACE_COUNT; place++)
    if (backupName(*place) == name) return place;
  return nullptr;
}

std::string backupName(const SavedPlace& place) { return std::string(place.space) + "/" + place.key; }

std::string backupWrite(const Backup& backup) {
  std::string out(HEAD, HEAD_SIZE);
  for (const auto& item : backup) {
    if (!placeOf(item.first) || item.second.size() > 0xFFFF) continue;
    out += (char)item.first.size();
    out += item.first;
    out += (char)(item.second.size() & 255);
    out += (char)(item.second.size() >> 8);
    out += item.second;
  }
  uint32_t sum = crc32(out.data(), out.size());
  for (int i = 0; i < 4; i++) out += (char)(sum >> i * 8 & 255);
  return out;
}

bool backupRead(const std::string& file, Backup& backup) {
  backup.clear();
  if (file.size() < HEAD_SIZE + SUM_SIZE || file.compare(0, HEAD_SIZE, HEAD, HEAD_SIZE)) return false;
  size_t end = file.size() - SUM_SIZE, at = HEAD_SIZE;
  uint32_t sum = 0;
  for (int i = 0; i < 4; i++) sum |= (uint32_t)(uint8_t)file[end + i] << i * 8;
  if (sum != crc32(file.data(), end)) return false;
  Backup found;
  while (at < end) {
    size_t named = (uint8_t)file[at++];
    if (end - at < named + 2) return false;
    std::string name = file.substr(at, named);
    at += named;
    size_t size = (uint8_t)file[at] | (size_t)(uint8_t)file[at + 1] << 8;
    at += 2;
    if (end - at < size) return false;
    const SavedPlace* place = placeOf(name);
    if (place && (place->as != SavedAs::Number || size == 1)) found[name] = file.substr(at, size);
    at += size;
  }
  backup.swap(found);
  return true;
}
