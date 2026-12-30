// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Typed notes: Markdown files in /owly/notes, beside the voice notes. Call from loop() only.
#pragma once
#include <Arduino.h>

#include <string>
#include <vector>

#include "core/text/note_text.h"

struct NoteFile {
  String name;  // "Shopping.md"
  uint32_t size = 0, at = 0;  // bytes; when last written
};

const int MAX_NOTE_FILES = 40;

std::vector<NoteFile> noteList();  // newest first
bool noteRead(const String& name, std::string& text);
bool noteWrite(const String& name, const std::string& text);
bool noteDelete(const String& name);
bool noteExists(const String& name);
String noteFreeName(const std::string& text);  // a name from the text that is not taken
uint32_t notesVersion();                       // changes when a note does
uint32_t notesCardId();                        // tells one card from another, for syncing
