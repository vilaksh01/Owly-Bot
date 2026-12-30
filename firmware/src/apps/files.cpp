// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Files: the two storages as on a phone (the inside one only to look at), then the SD card to look around,
// read text, play sound, delete with a hold.
#include <Arduino.h>

#include <algorithm>
#include <vector>

#include "apps/apps.h"
#include "hal/canvas.h"
#include "core/state.h"
#include "core/store.h"
#include "hal/volumes.h"
#include "ui/views/storage_view.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

struct Entry {
  String name;
  bool folder;
  uint32_t size;
};
static std::vector<Entry> entries;
static String folder = "/", opened;  // opened: the file (or folder) being looked at, or ""
static bool creating = false;        // the "new" menu is showing
static int volume = -1;              // -1 the storages, 0 internal, 1 the SD card

static String join(const String& dir, const String& name) { return dir == "/" ? "/" + name : dir + "/" + name; }

static String sizeText(uint32_t bytes) {
  if (bytes >= 1048576) return String(bytes / 1048576.0f, 1) + " MB";
  if (bytes >= 1024) return String(bytes / 1024) + " KB";
  return String(bytes) + " B";
}

static bool isText(const String& n) {
  String s = n;
  s.toLowerCase();
  for (const char* e : {".txt", ".json", ".jsonl", ".csv", ".log", ".md", ".ini", ".yaml"})
    if (s.endsWith(e)) return true;
  return false;
}
static bool isPicture(const String& n) {
  String s = n;
  s.toLowerCase();
  return s.endsWith(".png") || s.endsWith(".jpg") || s.endsWith(".jpeg");
}
static bool isSound(const String& n) {
  String s = n;
  s.toLowerCase();
  return s.endsWith(".wav");
}

static void read() {
  entries.clear();
  File dir = disk().open(folder);
  for (File f = dir ? dir.openNextFile() : File(); f && entries.size() < 80; f = dir.openNextFile()) {
    String name = f.name();
    name = name.substring(name.lastIndexOf('/') + 1);
    if (name.startsWith(".") || name == "System Volume Information") continue;
    entries.push_back({name, f.isDirectory(), (uint32_t)f.size()});
  }
  std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
    return a.folder != b.folder ? a.folder : a.name < b.name;
  });
}

static void onEntry(lv_event_t* e) {
  const Entry& f = entries[(int)(intptr_t)lv_event_get_user_data(e)];
  String path = join(folder, f.name);
  if (f.folder) folder = path;
  else if (isSound(f.name)) return filesPlayRecording(path);
  else opened = path;
  rebuildPage();
}

static String leaf(const String& path) { return path.substring(path.lastIndexOf('/') + 1); }
static String parent(const String& path) {
  int slash = path.lastIndexOf('/');
  return slash > 0 ? path.substring(0, slash) : String("/");
}

// A name the card will accept, or "" with the reason shown.
static String checked(String name) {
  name.trim();
  name.replace("\n", "");
  const char* bad = "/\\:*?\"<>|";
  bool ok = name.length() && name != "." && name != "..";
  for (const char* c = bad; *c; c++) ok &= name.indexOf(*c) < 0;
  if (!ok) {
    toast("Not a valid name", "Avoid / \\ : * ? \" < > |", SIGNAL);
    return "";
  }
  return name;
}

static bool taken(const String& path) {
  if (!disk().exists(path)) return false;
  toast("Already exists", leaf(path), SIGNAL);
  return true;
}

static void newFile(const String& typed) {
  String name = checked(typed);
  if (!name.length()) return;
  if (name.indexOf('.') < 0) name += ".txt";
  String path = join(folder, name);
  if (taken(path)) return;
  File f = disk().open(path, FILE_WRITE);
  if (!f) return toast("Could not create", name, SIGNAL);
  f.close();
  opened = path;
}

static void newFolder(const String& typed) {
  String name = checked(typed);
  if (name.length() && !taken(join(folder, name))) disk().mkdir(join(folder, name));
}

static void renameTo(const String& typed) {
  String name = checked(typed);
  if (!name.length() || name == leaf(opened)) return;
  String path = join(parent(opened), name);
  if (taken(path)) return;
  if (disk().rename(opened, path)) opened = path;
  else toast("Could not rename", name, SIGNAL);
}

static void saveContents(const String& text) {
  if (!storeWrite(opened, std::string(text.c_str(), text.length()))) toast("Could not save", leaf(opened), SIGNAL);
}

static void onNewMenu(lv_event_t*) {
  creating = true;
  rebuildPage();
}
static void onNewFile(lv_event_t*) {
  creating = false;
  typeText("File name, with extension", "", 40, newFile);
  rebuildPage();
}
static void onNewFolder(lv_event_t*) {
  creating = false;
  typeText("Folder name", "", 40, newFolder);
  rebuildPage();
}
static void onRename(lv_event_t*) { typeText("Rename (extension too)", leaf(opened), 60, renameTo); }

static void onEdit(lv_event_t*) {  // the whole file, so only small ones
  std::string text;
  if (!storeRead(opened, text)) return (void)toast("Could not read", leaf(opened), SIGNAL);
  typeText(leaf(opened).c_str(), String(text.c_str()), 1000, saveContents);
}

static void onDelete(lv_event_t*) {
  File f = disk().open(opened);
  bool isFolder = f && f.isDirectory();
  f.close();
  bool gone = isFolder ? disk().rmdir(opened) : disk().remove(opened);
  if (gone) {
    toast("Deleted", leaf(opened), SIGNAL);
    opened = "";
  } else {
    toast("Not deleted", isFolder ? "The folder is not empty" : "The card refused", SIGNAL);
  }
  rebuildPage();
}

static void onFolderHold(lv_event_t* e) {
  opened = join(folder, entries[(int)(intptr_t)lv_event_get_user_data(e)].name);
  rebuildPage();
}

// The first few thousand characters, with line breaks kept.
static String preview(const String& path) {
  File f = disk().open(path);
  String out;
  out.reserve(3000);
  while (f && f.available() && out.length() < 3000) {
    int c = f.read();
    if (c == '\n' || (c >= 32 && c < 127)) out += (char)c;
    else if (c == '\t') out += "  ";
    else if (c >= 0xC0) out += '?';
  }
  if (f && f.available()) out += "\n...";
  f.close();
  return out;
}

// The picture, fitted into the space above the buttons. Kept for the next one rather than freed
// under a screen that may still be drawing it.
static const int PIC_W = 304, PIC_H = 132, PIC_MAX = 700 * 1024;
static uint16_t* pictureBuffer;
static lv_image_dsc_t pictureImage;

static bool showPicture(lv_obj_t* scr, const String& path, const String& name, uint32_t size) {
  if (!size || size > PIC_MAX) return false;
  if (!pictureBuffer) pictureBuffer = (uint16_t*)ps_malloc(PIC_W * PIC_H * 2);
  uint8_t* data = (uint8_t*)ps_malloc(size);
  File f = disk().open(path);
  bool ok = pictureBuffer && data && f && f.read(data, size) == size;
  f.close();
  if (ok) {
    Canvas canvas;
    canvas.setBuffer(pictureBuffer, PIC_W, PIC_H, 16);
    canvas.fillScreen(TFT_BLACK);
    String lower = name;
    lower.toLowerCase();
    // Zoom 0: scaled to fit, keeping its shape
    ok = lower.endsWith(".png") ? canvas.drawPng(data, size, 0, 0, PIC_W, PIC_H, 0, 0, 0.0f, 0.0f, CENTRE)
                                : canvas.drawJpg(data, size, 0, 0, PIC_W, PIC_H, 0, 0, 0.0f, 0.0f, CENTRE);
  }
  free(data);
  if (!ok) {
    toast("Cannot show it", name, SIGNAL);
    return false;
  }
  pictureImage = {};
  pictureImage.header.magic = LV_IMAGE_HEADER_MAGIC;
  pictureImage.header.cf = LV_COLOR_FORMAT_RGB565_SWAPPED;
  pictureImage.header.w = PIC_W;
  pictureImage.header.h = PIC_H;
  pictureImage.header.stride = PIC_W * 2;
  pictureImage.data_size = PIC_W * PIC_H * 2;
  pictureImage.data = (const uint8_t*)pictureBuffer;
  lv_image_cache_drop(&pictureImage);
  lv_obj_t* frame = box(scr, 8, 56, PIC_W, PIC_H, pal->card, 16);
  lv_obj_set_style_clip_corner(frame, true, 0);
  lv_obj_t* image = lv_image_create(frame);
  lv_image_set_src(image, &pictureImage);
  lv_obj_set_pos(image, 0, 0);
  return true;
}

static void viewer(lv_obj_t* scr) {
  String name = leaf(opened);
  File f = disk().open(opened);
  bool isFolder = f && f.isDirectory();
  uint32_t size = f && !isFolder ? f.size() : 0;
  f.close();
  label(scr, name, &owlyFont16, pal->text, 12, 33, 296);
  bool editable = !isFolder && isText(name) && size <= 1000;
  if (!isFolder && isPicture(name) && showPicture(scr, opened, name, size)) {
    // the picture is the preview
  } else if (!isFolder && isText(name)) {
    lv_obj_t* c = box(scr, 8, 56, 304, 130, pal->card, 16);
    lv_obj_set_scrollable(c, true);
    lv_obj_set_clickable(c, true);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    lv_obj_t* t = label(c, preview(opened), &lv_font_unscii_8, pal->text, 10, 10);
    lv_obj_set_width(t, 284);
    lv_obj_set_style_text_line_space(t, 3, 0);
  } else {
    iconTile(scr, 128, 76, 64, pal->raised, isFolder ? Icon::Folder : Icon::Card);
    lv_obj_align(label(scr, isFolder ? String("Folder") : sizeText(size), &owlyFont14, pal->dim, 0, 0),
                 LV_ALIGN_TOP_MID, 0, 154);
  }
  int count = editable ? 3 : 2, w = (304 - (count - 1) * 8) / count, x = 8;
  if (editable) {
    pressable(button(scr, LV_SYMBOL_EDIT "  Edit", x, BOTTOM - 42, w, 42, pal->card, pal->text), onEdit);
    x += w + 8;
  }
  pressable(button(scr, "Rename", x, BOTTOM - 42, w, 42, pal->card, pal->text), onRename);
  confirmButton(scr, LV_SYMBOL_TRASH "  Delete", "Tap again", x + w + 8, BOTTOM - 42, w, 42, onDelete);
}

static void newMenu(lv_obj_t* scr) {
  label(scr, "New", &owlyFont20, pal->text, 14, 34);
  pressable(button(scr, LV_SYMBOL_FILE "  Text file", 8, 76, 304, 50, pal->card, pal->text), onNewFile);
  pressable(button(scr, LV_SYMBOL_DIRECTORY "  Folder", 8, 134, 304, 50, pal->card, pal->text), onNewFolder);
}

// ---- the storages
static void openInside(lv_event_t*) { volume = 0, rebuildPage(0); }
static void openCard(lv_event_t*) { volume = 1, folder = "/", rebuildPage(0); }

static void storages(lv_obj_t* scr) {
  storageCards(makeList(scr, 34, 206), openInside, openCard);
}

static void internal(lv_obj_t* scr) {
  Volume in = volumeInside();
  label(scr, "Internal storage", &owlyFont20, pal->text, 14, 32);
  lv_obj_t* list = makeList(scr, 60, 180);
  infoRow(list, "Total", sizeLabel(in.total, true));
  for (int i = 0; i < in.count; i++) infoRow(list, in.parts[i].name, sizeLabel(in.parts[i].bytes, true));
  infoRow(list, "Free", sizeLabel(in.freeBytes(), true));
  label(list, "Managed by Owly. Nothing here to change.", &owlyFont12, pal->dim, 0, 0, 0);
}

static void build(lv_obj_t* scr) {
  if (volume < 0) return storages(scr);
  if (volume == 0) return internal(scr);
  if (!storeReady()) {
    iconTile(scr, 128, 80, 64, pal->raised, Icon::Card);
    lv_obj_align(label(scr, "No SD card", &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 48);
    return;
  }
  if (opened.length()) return viewer(scr);
  if (creating) return newMenu(scr);
  read();
  label(scr, folder == "/" ? String("SD card") : folder, &owlyFont12, pal->dim, 14, 36, 230);
  lv_obj_t* add = button(scr, LV_SYMBOL_PLUS "  New", 232, 30, 80, 26, pal->text, pal->bg);
  lv_obj_set_ext_click_area(add, 8);
  pressable(add, onNewMenu);
  if (entries.empty()) {
    lv_obj_align(label(scr, "Empty folder", &owlyFont16, pal->dim, 0, 0), LV_ALIGN_CENTER, 0, 0);
    return;
  }
  lv_obj_t* list = makeList(scr, 60, 180);
  for (size_t i = 0; i < entries.size(); i++) {
    const Entry& f = entries[i];
    lv_obj_t* c = card(list, 46);
    Icon icon = f.folder ? Icon::Folder : isSound(f.name) ? Icon::Wave : isText(f.name) ? Icon::Text : isPicture(f.name) ? Icon::Camera : Icon::Card;
    iconTile(c, 8, 7, 32, f.folder ? SIGNAL : pal->raised, icon);
    label(c, f.name, &owlyFont14, pal->text, 50, 15, f.folder ? 222 : 180);
    lv_obj_align(label(c, f.folder ? String(LV_SYMBOL_RIGHT) : sizeText(f.size), &owlyFont12, pal->dim, 0, 0),
                 LV_ALIGN_RIGHT_MID, -14, 0);
    pressable(c, onEntry, i);
    if (f.folder) holdable(c, onFolderHold, i);  // rename or delete a folder
  }
}

static void action() {
  if (volume == 1) onNewMenu(nullptr);
}

static bool back() {
  if (volume == 0 || (volume == 1 && folder == "/" && !opened.length() && !creating)) {
    volume = -1;
    return true;
  }
  if (volume < 0) return false;
  if (creating) {
    creating = false;
    return true;
  }
  if (opened.length()) {
    opened = "";
    return true;
  }
  if (folder == "/") return false;
  int slash = folder.lastIndexOf('/');
  folder = slash > 0 ? folder.substring(0, slash) : String("/");
  return true;
}
static bool jumped = false;  // filesShow has chosen the file: entering must keep it

void filesShow(const String& path) {  // from a banner that leads to a file
  volume = 1, creating = false;
  opened = path;
  folder = parent(path);
  if (currentPage() == FILES) return rebuildPage();
  jumped = true;
  openPage(FILES);
}

static void enter() {
  if (jumped) {
    jumped = false;
    return;
  }
  volume = -1;
  folder = "/";
  opened = "";
  creating = false;
}

const App filesApp = {"Files", build, nullptr, action, back, enter, false};
