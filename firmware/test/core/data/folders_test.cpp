// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/folders.h"

#include <string>

#include <string>
#include <vector>

#include "test/check.h"

TEST(folderLayout) {
  Folders f;
  foldersShipped(f);
  CHECK(f.count() == 2 && f.name(0) == "Tools" && f.name(1) == "More");
  CHECK(f.where("L9") == 0 && f.where("L2") == 1 && f.where("L0") == -1);  // Calc in Tools, Inbox on the shelf
  CHECK(f.where("Cbounce.lua") == -1);                                      // a new app starts on the shelf

  int games = f.make("Games");  // Bounce, Dice and Paint, dropped onto each other
  CHECK(games == 2 && f.name(games) == "Games");
  f.put("Cbounce.lua", games), f.put("Cdice.lua", games), f.put("Cpaint.lua", games);
  CHECK(f.count(games) == 3 && f.where("Cdice.lua") == games);

  f.rename(games, "  Fun and games, and more  ");  // spaces trimmed, cut to ten letters
  CHECK(f.name(games) == "Fun and ga");
  f.rename(games, "   ");  // an empty name changes nothing
  CHECK(f.name(games) == "Fun and ga");

  Folders again;
  again.load(f.save());  // survives a restart
  CHECK(again.count() == 3 && again.where("Cpaint.lua") == games && again.name(games) == "Fun and ga");
  CHECK(again.where("L9") == 0);

  f.put("Cbounce.lua", -1), f.put("Cdice.lua", -1);  // taking out
  CHECK(f.where("Cbounce.lua") == -1 && f.count(games) == 1);
  f.put("Cpaint.lua", -1);  // the last one out: the folder is gone
  CHECK(!f.exists(games) && f.count() == 2);
  CHECK(f.make("Again") == games);  // its place is free for the next

  Folders full;  // never more folders than there is room for
  for (int i = 0; i < Folders::MAX; i++) CHECK(full.make("x") == i);
  CHECK(full.make("y") == -1);

  Folders rough;  // damaged or hand-edited text is read as far as it makes sense
  rough.load("F\t0\tOne\nM\t0\tL1\nM\t5\tL2\nnonsense\nF\tx\tBad\nM\t0\t\nF\t1\n\t\t\n");
  CHECK(rough.count() == 1 && rough.where("L1") == 0 && rough.where("L2") == -1);
  rough.put("L3\tx\n", 0);  // control characters are not kept in a key
  CHECK(rough.save().find('\r') == std::string::npos && rough.where("L3x") == 0);
  f.rename(games, "\xF0\x9F\x8E\xAE games and fun");  // an emoji counts as one letter
  CHECK(f.name(games) == "\xF0\x9F\x8E\xAE games an");
  rough.put("L4", 6);  // a folder that does not exist
  CHECK(rough.where("L4") == -1);
}

TEST(onlyWhatIsInAFolderIsListed) {
  Folders f;
  int tools = f.make("Tools");
  f.put("L1", tools), f.put("L2", tools), f.put("L1", -1);
  f.put("", tools), f.put("L3", 7), f.put("L4", Folders::MAX);  // no app, and folders that are not there
  CHECK(f.keys() == std::vector<std::string>{"L2"});
}

TEST(namesAndPlacesAreLimited) {
  Folders f;
  int a = f.make("");
  CHECK(f.name(a) == "Folder");
  f.rename(a, "Fun  "), f.rename(a, ""), f.rename(Folders::MAX, "Nobody");
  CHECK(f.name(a) == "Fun");
  for (int i = 0; i < Folders::KEPT + 5; i++) f.put("C" + std::to_string(i), a);
  CHECK(f.count(a) == Folders::KEPT);
  Folders again;
  again.load(f.save() + "M0\tone too many");
  CHECK(again.count(a) == Folders::KEPT && again.save() == f.save());
}

TEST(damagedFoldersAreLeftOut) {
  for (const char* text : {"", "\n\n", "F", "F9\tNine", "Fx\tName", "F0", "F0\t", "M0\tL1", "?0\tL1", "F0 Tools"}) {
    Folders f;
    f.load(text);
    CHECK(f.count() == 0 && f.keys().empty());
  }
}

TEST(aFolderLeftEmptyIsGone) {
  Folders f;
  int a = f.make("A"), b = f.make("B");
  f.put("L1", a), f.put("L2", b);
  f.put("L1", b);
  CHECK(!f.exists(a) && f.exists(b) && f.count(b) == 2);
  f.put("L9", b), f.put("L9", b);  // put where it already is
  CHECK(f.count(b) == 3);
  Folders g;
  g.load("F\t1\tGames\nM\t1\tL1\nM\t2\tL2\nX\t1\tL3\n");  // no folder 2, and no line called X
  CHECK(g.where("L1") == 1 && g.where("L2") == -1 && g.where("L3") == -1 && g.keys().size() == 1);
}
