// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/folders.h"

// Control characters and edge spaces out, and at most `most` characters: a letter or an emoji is one,
// whatever the bytes it takes.
static std::string clean(const std::string& s, size_t most) {
  std::string out;
  size_t chars = 0;
  for (unsigned char c : s) {
    if (c < 32 || c == 127 || (c == ' ' && out.empty())) continue;  // no tabs or line ends: the saved text is made of them
    bool inside = (c & 0xC0) == 0x80;  // a later byte of a character
    if (!inside && chars >= most) break;
    chars += !inside;
    out += (char)c;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

int Folders::where(const std::string& key) const {
  for (const Place& p : places_)
    if (p.key == key) return exists(p.folder) ? p.folder : -1;
  return -1;
}

void Folders::forget(const std::string& key) {
  for (size_t i = 0; i < places_.size(); i++)
    if (places_[i].key == key) return (void)places_.erase(places_.begin() + i);
}

void Folders::put(const std::string& key, int folder) {
  std::string k = clean(key, 60);
  if (k.empty() || (folder >= 0 && !exists(folder))) return;
  int old = where(k);
  forget(k);
  if (folder >= 0 && (int)places_.size() < KEPT) places_.push_back({k, folder});  // the shelf is the default
  if (old >= 0 && !count(old)) used_[old] = false, names_[old].clear();  // the one it left is empty now
}

int Folders::make(const std::string& name) {
  for (int i = 0; i < MAX; i++)
    if (!used_[i]) {
      std::string n = clean(name, NAME);
      used_[i] = true;
      names_[i] = n.empty() ? "Folder" : n;
      return i;
    }
  return -1;
}

void Folders::rename(int folder, const std::string& name) {
  std::string n = clean(name, NAME);
  if (exists(folder) && !n.empty()) names_[folder] = n;
}

int Folders::count(int folder) const {
  int n = 0;
  for (const Place& p : places_) n += p.folder == folder;
  return n;
}

int Folders::count() const {
  int n = 0;
  for (bool u : used_) n += u;
  return n;
}

std::vector<std::string> Folders::keys() const {
  std::vector<std::string> out;
  for (const Place& p : places_) out.push_back(p.key);
  return out;
}

void Folders::tidy() {
  for (int i = 0; i < MAX; i++)
    if (used_[i] && !count(i)) used_[i] = false, names_[i].clear();
}

std::string Folders::save() const {
  std::string out;
  for (int i = 0; i < MAX; i++)
    if (used_[i]) out += "F\t" + std::to_string(i) + "\t" + names_[i] + "\n";
  for (const Place& p : places_) out += "M\t" + std::to_string(p.folder) + "\t" + p.key + "\n";
  return out;
}

void Folders::load(const std::string& text) {
  *this = Folders();
  size_t from = 0;
  while (from < text.size()) {
    size_t end = text.find('\n', from);
    if (end == std::string::npos) end = text.size();
    std::string line = text.substr(from, end - from);
    from = end + 1;
    size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1);
    if (b == std::string::npos || a != 1 || b - a != 2 || line[a + 1] < '0' || line[a + 1] > '9') continue;
    int folder = line[a + 1] - '0';
    std::string rest = line.substr(b + 1);
    if (folder >= MAX) continue;
    if (line[0] == 'F') {
      std::string n = clean(rest, NAME);
      if (!n.empty()) used_[folder] = true, names_[folder] = n;
    } else if (line[0] == 'M' && exists(folder) && (int)places_.size() < KEPT) {
      std::string k = clean(rest, 60);
      if (!k.empty()) places_.push_back({k, folder});
    }
  }
  tidy();
}

void foldersShipped(Folders& f) {
  int tools = f.make("Tools"), more = f.make("More");
  for (int app : {9, 10, 13, 14, 15, 16, 17, 18}) f.put("L" + std::to_string(app), tools);  // Calc, Focus, Clock, To-do, Notes, Expenses, Weather, Cards
  for (int app : {2, 3, 4, 5, 11, 12}) f.put("L" + std::to_string(app), more);       // Music, Recorder, Files, Play, Scripts, Wi-Fi
}
