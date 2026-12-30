// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/inbox.h"

#include "core/text/clock_text.h"
#include "core/text/plain_text.h"
#include "core/state.h"

void removeMessage(uint32_t uid) {
  for (int i = 0; i < st.noteCount; i++) {
    if (st.notes[i].uid != uid) continue;
    for (int j = i; j < st.noteCount - 1; j++) st.notes[j] = st.notes[j + 1];
    st.noteCount--;
    if (st.unread > st.noteCount) st.unread = st.noteCount;
    st.dirty = true;
    return;
  }
}

void addMessage(uint32_t uid, const String& app, const String& title, const String& body,
                uint32_t color, const String& at) {
  removeMessage(uid);
  for (int i = min(st.noteCount, MAX_NOTES - 1); i > 0; i--) st.notes[i] = st.notes[i - 1];
  Note& n = st.notes[0];
  n.clearsOnPhone = false;  // the slot still holds the message that was here before
  n.fromPhone = uid < LOCAL_IDS;
  n.source = "";
  n.uid = uid;
  n.app = plain(app, 12);
  n.title = plain(title, 40);
  n.body = plain(body, 160);
  n.color = color;
  n.at = at.length() ? at : timeNow();
  if (st.noteCount < MAX_NOTES) st.noteCount++;
  st.dirty = true;
}

void addEvent(const String& who, const String& title, const String& body, uint32_t color) {
  static uint32_t next = LOCAL_IDS;
  addMessage(next++, who, title, body, color);
}
