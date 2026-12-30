// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The apps, and what they ask of each other. What an app is: ui/app.h.
#pragma once
#include "ui/app.h"

extern const Apps APPS_LIST;  // for uiBegin()

extern const App homeApp, appsApp, inboxApp, agentsApp, remoteApp, recorderApp, filesApp, petApp, playApp,
    settingsApp, calcApp, focusApp, scriptsApp, wifiApp, runnerApp, clockApp,
    todoApp, notesApp, spendApp, weatherApp, cardsApp, torchApp, computerApp;

// ---- one app asking another ----
void filesShow(const String& path);  // open Files on this file, on the card
const char* launcherName(int choice);  // what a Home spot can hold
int launcherCount();
void filesPlayRecording(const String& path);  // open the recorder on this file
void settingsOpenClock();  // Date and time > Set by hand
void agentsOpenDeck();  // the shortcut tiles
void agentsOpenLimits();
void runnerOpen(const String& file);  // start a card app from /owly/apps
String appTitle(const String& file);
void runnerPoll(bool screenOn);
