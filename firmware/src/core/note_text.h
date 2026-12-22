// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The text rules for notes and reminders, with no hardware in them, so they are tested on the computer.
#pragma once
#include <stdint.h>

#include <string>

const size_t NOTE_LIMIT = 4000;  // bytes: what one message over Bluetooth can carry

std::string noteFileName(const std::string& text);  // from its first line; "Note.md" if nothing usable
bool noteNameSafe(const std::string& name);         // a .md file in the notes folder and nowhere else
uint32_t textHash(const std::string& text);         // FNV-1a, the same on both ends of a sync
int parseClock(const std::string& typed);           // "18:30", "6pm", "930" -> minutes after midnight, or -1
