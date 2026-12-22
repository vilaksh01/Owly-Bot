// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>

#include <string>

// The microSD card. Everything lives in /owly; nothing else on the card is touched,
// and the card is never formatted. The device works without one.
//
//   config.json     yours to edit: important words, apps that never buzz, message history
//   names.json      names you gave your devices
//   usage.json      last usage readings, so they survive a restart
//   approvals.csv   what was approved, denied or left to the computer
//   messages.csv    message history, only if "save_messages" is true
//   sounds/x.wav    replaces a built-in tone (names are in fx.cpp)

void storeBegin();
void storePoll();
void storeFlush();  // write what is waiting, before switching off
String storeSummary();  // for the Settings screen
bool storeReady();
void storeRemount();  // when the card has stopped answering
void storePretendNoCard();  // for tests: act as a unit without one, until restarted
// The whole file. False if it is missing, over `limit`, or did not come off the card complete,
// so that a bad read is never saved back over the file.
bool storeRead(const String& path, std::string& out, size_t limit = 32 * 1024);
// Replaces a file, and never with a worse one: the card can refuse a write and still report
// success, so the text is written beside the file, read back, and only then renamed over it.
bool storeWrite(const String& path, const std::string& text);

bool storeImportant(const String& text);  // contains one of your words
bool storeQuietApp(const String& appId);

void storeMessage(const String& app, const String& title, const String& body);
void storeDecision(const char* decision);  // about the question in st.ask
void storeUsageChanged();

// Editable on the device; written back to config.json and names.json when a card is there.
String storeImportantWords();                   // "urgent, asap"
void storeSetImportantWords(const String& list);
String storeDeviceName(const String& id);       // "" if you have not named it
void storeSetDeviceName(const String& id, const String& name);

const uint8_t* storeSound(const char* name, size_t& length);  // nullptr = use the built-in one
