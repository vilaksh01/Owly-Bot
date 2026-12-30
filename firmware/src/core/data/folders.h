// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Which folder each app on the Apps screen lives in, and what the folders are called. No hardware
// here, so it can be tested on a computer. An app is named by a key: "L" and its number for the
// built-in ones, "C" and its file name for the ones from the card.
#pragma once
#include <string>
#include <vector>

class Folders {
 public:
  static const int MAX = 8;        // folders
  static const int NAME = 10;      // letters in a name
  static const int KEPT = 120;     // apps remembered, so the saved text stays small

  int where(const std::string& key) const;  // the folder it is in, or -1 for the shelf
  void put(const std::string& key, int folder);  // -1 puts it back on the shelf
  void forget(const std::string& key);
  int make(const std::string& name);  // a new folder: its number, or -1 when there are too many
  void rename(int folder, const std::string& name);
  bool exists(int folder) const { return folder >= 0 && folder < MAX && used_[folder]; }
  const std::string& name(int folder) const { return names_[folder]; }
  int count(int folder) const;
  int count() const;  // folders
  std::vector<std::string> keys() const;  // every app that is in a folder
  void tidy();  // a folder with nothing in it is gone

  std::string save() const;
  void load(const std::string& text);  // anything unreadable is left out

 private:
  bool used_[MAX] = {};
  std::string names_[MAX];
  struct Place {
    std::string key;
    int folder;
  };
  std::vector<Place> places_;
};

// What a new Owly starts with: Tools and More, holding the built-in apps they held before.
void foldersShipped(Folders& f);
