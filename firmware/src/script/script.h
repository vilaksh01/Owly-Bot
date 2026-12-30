// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Lua scripts from /owly/scripts, run in their own task on the second core.
// A script can only reach the device through the `owly` table; anything that touches the
// screen, the card or Bluetooth is handed to loop() and done there.
#pragma once
#include <Arduino.h>

// Writes the examples if there is no scripts folder yet. `awake` keeps the screen on while a script asks for it.
void scriptBegin(void (*awake)());
void scriptPoll();   // call from loop()

bool scriptRun(const String& name);  // a file in /owly/scripts; false if one is already running
void scriptStop();
bool scriptRunning();
String scriptName();  // the one running, or the last one
String scriptLog();   // what it printed, newest at the end
int scriptList(String* names, int most);
// One script can start by itself after power on and keep running. It gives way to whatever
// else is run and comes back afterwards. "" for none. It is left out after a crash.
void scriptSetStartup(const String& name);
bool scriptIsStartup(const String& name);
bool scriptInBackground();  // what is running started by itself
// Would it compile? "" if so, else Lua's words for what is wrong, as "name:line: ...". Runs nothing.
String scriptCheck(const String& name, const char* code, size_t length);

// ---- card apps: scripts in /owly/apps that draw their own screen ----
// An app reaches the device only through the `owly` table. It draws into its own picture, which
// the app page shows below the header; the back button and the circles stay with Owly.
const int APP_W = 320, APP_H = 210;
int scriptApps(String* files, int most);
bool scriptRunApp(const String& file);
bool scriptIsApp();                          // what is running (or ran last) is an app
bool scriptFrame(uint16_t* to);              // copies a newly drawn picture; false if none
void scriptTouch(int x, int y, bool down);   // the finger, in the app's coordinates
void scriptPress();                          // the right circle
void scriptVisible(bool visible);            // hidden apps wait at their next frame
