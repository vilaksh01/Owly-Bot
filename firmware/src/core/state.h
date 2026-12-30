// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>

// What the device currently knows. Written by ble.cpp and protocol.cpp, drawn by ui.cpp.
// Everything here is touched only from loop(), so it needs no locking.

struct Note {
  uint32_t uid = 0;
  uint32_t color = 0;  // 0xRRGGBB, per app
  String at;            // "14:05" when it was sent
  String app, title, body;
  bool clearsOnPhone = false;  // safe to dismiss on the iPhone too (see bleDismiss)
  bool fromPhone = false;
  String source;  // the computer that sent it, when one did
};

// A call on the iPhone, ringing or in progress. The sound stays on the phone.
struct Call {
  bool ringing = false, active = false;
  bool canAccept = false, canEnd = false;  // what the phone says it will let us do
  uint32_t uid = 0;
  String who, app;
};

struct Session {
  bool used = false;
  uint16_t conn = 0;  // which computer reported it
  String agent, account, host, sid, state, msg;
  String doing, model;  // what it is doing now, and on which model
  int context = -1;     // percent of the context window used, -1 = unknown
  int contextK = 0;     // thousands of tokens in it, when the percentage is not known
  String task, reply;   // what you asked, and the last thing it said
  String steps[3];      // what it did lately, newest last
  String todoNow;       // the step of its own list it is on
  int todoDone = 0, todoTotal = 0;
  uint32_t sinceMs = 0;  // when this task started
  String sent;           // a stop or message from here that it has not picked up yet
  String project;        // the folder it works in, by name
  bool watch = false;    // "ping me" when it finishes or needs you
  uint32_t seenMs = 0;
};

struct Usage {
  bool used = false;
  String agent, account;
  String host;  // the computer signed in to it, if one is now
  int32_t tokens = -1;  // used in the last five hours on that computer, -1 = unknown
  int h5 = -1, d7 = -1;               // percent used, -1 = unknown
  uint32_t h5Reset = 0, d7Reset = 0;  // millis() deadline, 0 = unknown
  uint32_t limitsMs = 0;  // when h5 and d7 last arrived, 0 = read back from the card
  bool test = false;      // came over the USB cable: shown, never saved
  uint32_t seenMs = 0;
};

// What a session has changed in its project, as the computer last answered.
struct Changes {
  static const int MAX = 8;
  uint16_t conn = 0;
  String sid;
  bool loaded = false;
  uint32_t askedMs = 0;
  int files = 0, added = 0, removed = 0, count = 0;
  String branch, problem;
  struct File {
    String name, kind;  // "new", "edit" or "gone"
    int added = 0, removed = 0;
  } list[MAX];
  // What the session did, newest first, and the project's last commits.
  static const int STEPS = 14, COMMITS = 8;
  struct Step {
    String kind, title, detail, ago;
  } flow[STEPS];
  struct Commit {
    String hash, subject, ago, ref;
  } log[COMMITS];
  int steps = 0, commits = 0;
};

struct Ask {
  bool active = false;
  uint16_t conn = 0;
  String id, agent, account, host, tool, hint;
  String options[4];  // a question with answers, rather than a permission
  int optionCount = 0;
  uint32_t sinceMs = 0;
};

struct Toast {
  String head, body;
  uint32_t color = 0;
  uint32_t atMs = 0;  // 0 = none
  uint32_t uid = 0;   // the message it announces, 0 if it is only news
};

struct Actions {  // commands the computer's owner has listed in ~/.owly/actions.json
  uint16_t conn = 0;
  static const int MAX = 30;  // five pages of six
  int count = 0;
  String label[MAX];
  String icon[MAX];
};

struct Device {  // one connected phone or computer
  bool used = false;
  uint16_t conn = 0;
  String name, os, id;  // id: the Bluetooth address, for remembering a name
  bool phone = false;
  bool bridge = false;  // runs owly.py, so it can take commands
  bool media = false;   // listens to media keys (paired as a remote)
};

const int MAX_DEVICES = 4;
const int MAX_NOTES = 40;
const uint32_t LOCAL_IDS = 0xE0000000;  // ids from here up did not come from the iPhone
const int MAX_SESSIONS = 8;
const int MAX_USAGE = 10;  // several accounts, for several agents

struct State {
  Call call;
  Note notes[MAX_NOTES];  // newest first
  int noteCount = 0;
  int unread = 0;
  Session sessions[MAX_SESSIONS];
  Usage usage[MAX_USAGE];
  Ask ask;
  Actions decks[MAX_DEVICES];  // each computer's own keys, so you can pick which one to drive
  Actions* deckOf(uint16_t conn) {
    for (auto& d : decks)
      if (d.count && d.conn == conn) return &d;
    return nullptr;
  }
  Changes changes;
  Toast toast;
  Device devices[MAX_DEVICES];
  uint16_t target = 0xFFFF;  // the device the Remote screen controls
  bool phone = false;  // iPhone notification service connected
  int computers = 0;   // links that are not the iPhone
  bool clockSet = false;
  bool clockFresh = false;  // set by a phone, computer or web page since start
  String openApp;    // the web editor asked for this card app on screen
  uint8_t mood = 0;    // the owl's, a Mood from core/owl_mind.h
  uint32_t shotAt = 0;  // when to take a screenshot (millis, never 0), 0 for none: the panel button and the web page ask
  bool dirty = true;   // redraw needed
  bool rebuild = false;  // the page on screen has to be built again: files or a setting it shows have changed
};

extern State st;

void toast(const String& head, const String& body, uint32_t color);  // banner on screen
void addMessage(uint32_t uid, const String& app, const String& title, const String& body,
                uint32_t color, const String& at = "");  // put one at the top of the inbox
void addEvent(const String& who, const String& title, const String& body, uint32_t color);
String timeNow();  // "14:05", or "" before the clock is set

// Display text: the built-in fonts are ASCII only.
String plain(const String& in, size_t maxLen);
// A computer or phone as the screen calls it: "Sam's MacBook Pro" is "MacBook Pro".
String deviceName(const String& in);

// Local wall-clock time, from the iPhone or a computer.
void setClock(int year, int month, int day, int hour, int minute, int second);
void setClockEpoch(uint32_t localEpoch);
