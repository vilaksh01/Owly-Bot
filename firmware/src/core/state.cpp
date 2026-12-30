// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/state.h"

#include "core/text/plain_text.h"

State st;

void toast(const String& head, const String& body, uint32_t color) {
  st.toast.head = plain(head, 60);   // scrolls if long
  st.toast.body = plain(body, 120);  // two lines, then dots
  st.toast.color = color;
  st.toast.uid = 0;
  st.toast.atMs = millis() | 1;
  st.dirty = true;
}
