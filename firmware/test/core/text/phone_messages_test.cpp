// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/phone_messages.h"

#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "test/check.h"

// Each piece gets memory of its own size, so that reading past its end is caught.
static void hear(PhoneReply& reply, const std::string& bytes, size_t piece) {
  for (size_t at = 0; at < bytes.size(); at += piece) {
    std::vector<uint8_t> part(bytes.begin() + at, bytes.begin() + std::min(at + piece, bytes.size()));
    reply.add(part.data(), part.size());
  }
}

// One piece of an answer: which, how long, and the words.
static std::string field(char id, const std::string& text) {
  return std::string(1, id) + (char)(text.size() & 255) + (char)(text.size() >> 8) + text;
}

TEST(phoneMessages) {
  const uint8_t ringing[] = {0, 0x1C, 1, 1, 0x78, 0x56, 0x34, 0x92};
  PhoneEvent event;
  CHECK(phoneEvent(ringing, 8, event) && event.uid == 0x92345678 && event.category == 1);
  CHECK(event.preexisting && event.canAccept && event.canDecline && !event.removed);
  CHECK(!phoneEvent(ringing, 7, event));

  const std::string body(300, 'b');
  const std::string whole = std::string("\0\x07\0\0\0", 5) + field(0, "com.example.chat") + field(1, "Ada") + field(3, body) +
                            field(5, "20260102T030405");
  for (size_t piece : {size_t(1), size_t(20), whole.size()}) {
    PhoneReply reply;
    PhoneNote note;
    hear(reply, whole.substr(0, whole.size() - 1), piece);
    CHECK(!reply.note(7, note));
    hear(reply, whole.substr(whole.size() - 1), 1);
    CHECK(reply.note(7, note) && note.app == "com.example.chat" && note.title == "Ada" && note.body == body);
    CHECK(note.date == "20260102T030405" && !reply.note(8, note));  // another message's answer
    reply.start();
    CHECK(!reply.note(7, note));
  }

  PhoneReply reply;
  std::string name;
  hear(reply, std::string("\x01") + "com.example.chat" + '\0' + field(0, "Chat"), 9);
  CHECK(reply.appName("com.example.chat", name) && name == "Chat");
  CHECK(!reply.appName("com.example.mail", name) && !reply.appName(std::string(2000, 'x'), name));

  testSeed(5);  // anything at all, and real replies with bytes changed
  for (int round = 0; round < 50000; round++) {
    std::string bytes = whole;
    if (round % 2) bytes = std::string(testRandom() % 1200, (char)testRandom());
    for (int k = testRandom() % 6; k > 0 && !bytes.empty(); k--) bytes[testRandom() % std::min<size_t>(bytes.size(), 40)] = (char)testRandom();
    PhoneReply any;
    PhoneNote note;
    hear(any, bytes, 1 + testRandom() % 400);
    if (any.note(7, note)) CHECK(note.app.size() + note.title.size() + note.body.size() + note.date.size() < 900);
    any.appName("com.example.chat", name);
  }
}

TEST(anAppNameIsOnlyTakenFromItsOwnAnswer) {
  std::string app = "com.example.chat", id = app + '\0', name = "before";
  PhoneReply reply;
  auto says = [&](const std::string& bytes) {
    reply.start();
    hear(reply, bytes, 7);
    return reply.appName(app, name);
  };
  CHECK(!says(std::string("\x00", 1) + id + field(0, "Chat")));  // the answer to another question
  CHECK(!says("\x01" + app) && !says("\x01" + id));               // cut short
  CHECK(name == "before");
  CHECK(says("\x01" + id + field(0, "")) && name.empty());
}
