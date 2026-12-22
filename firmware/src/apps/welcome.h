// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Setting up a new Owly, a step at a time: names, pairing and Wi-Fi. Every step can be
// skipped, and Settings can run it again. Anything with a sensible default is not asked.
#pragma once

void welcomeShow();
bool welcomeActive();        // its page is on the screen
void welcomeKey(int circle);  // left goes back, right goes on
