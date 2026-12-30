// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// New versions of Owly, over Wi-Fi or from the card. A file is only staged: it becomes the
// running version after a tap on the device, and a version that fails to start is rolled back.
// An official release only takes updates sealed with the release key. A build of your own takes any Owly build.
#pragma once
#include <Arduino.h>

bool updateStart(size_t expected);  // expected: the file's size if known, for the progress bar
bool updateChunk(const uint8_t* data, size_t len);
bool updateFinish();                // checks the file; then waits for updateInstall()
void updateCancel();
const String& updateProblem();      // why the last one was turned down, or ""

bool updateOnCard();                // is there a /owly/update.bin?
void updateFromCard();              // stage it (takes a while)

bool updateWaiting();               // staged, waiting for your tap
bool updateInstall();               // true: the next start is the new version, so restart now
void updateDiscard();
bool updateRepaint();               // true once after the progress screen drew over everything

void updateConfirm();               // the running version works: keep it
void updateSelfCheck();             // over USB: does a right seal pass, a wrong one fail, and how long does it take
