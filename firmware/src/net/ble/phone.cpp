// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The iPhone over Bluetooth: its notifications and calls (ANCS), its clock (CTS) and its player (AMS).
#include <map>
#include <vector>

#include "core/data/inbox.h"
#include "core/music/media.h"
#include "core/text/phone_messages.h"
#include "core/text/plain_text.h"
#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"
#include "hal/clock.h"
#include "hal/fx.h"
#include "net/ble.h"
#include "net/ble/inside.h"

namespace ble {
uint16_t phoneConn = NO_CONN;

namespace {
uint32_t phoneSince = 0;  // when this link to the iPhone was made

// ---------------------------------------------------------------- the apps that messages come from

uint32_t appColor(const String& id) {
  if (id.indexOf("teams") >= 0) return 0x7B6CFF;
  if (id.indexOf("WhatsApp") >= 0 || id == "com.apple.MobileSMS") return 0x25D366;
  if (id.indexOf("Outlook") >= 0 || id.indexOf("mail") >= 0) return 0x1E90FF;
  if (id.indexOf("anthropic") >= 0) return 0xFF7A40;
  if (id.indexOf("openai") >= 0) return 0x10A37F;
  if (id.indexOf("perplexity") >= 0) return 0x20B8CD;
  if (id.indexOf("gemini") >= 0 || id.indexOf("copilot") >= 0) return 0x8E6CFF;
  if (id == "com.apple.mobilephone") return 0xFF3040;
  return 0x3090FF;
}

std::map<String, String> learned;  // bundle id -> the name the iPhone shows

String appName(const String& id) {
  static const char* const known[][2] = {
      {"com.microsoft.skype.teams", "Teams"},   {"com.microsoft.Office.Outlook", "Outlook"},
      {"net.whatsapp.WhatsApp", "WhatsApp"},    {"net.whatsapp.WhatsAppSMB", "WhatsApp"},    {"com.apple.MobileSMS", "Messages"},
      {"com.apple.mobilephone", "Phone"},       {"com.apple.mobilemail", "Mail"},
      {"com.apple.mobilecal", "Calendar"},      {"com.openai.chat", "ChatGPT"},
      {"com.anthropic.claude", "Claude"},       {"com.google.Gmail", "Gmail"},
      {"ph.telegra.Telegraph", "Telegram"},     {"com.tinyspeck.chatlyio", "Slack"},
      {"ai.perplexity.app", "Perplexity"},      {"com.google.gemini", "Gemini"},
      {"com.microsoft.copilot", "Copilot"},
  };
  for (auto& k : known)
    if (id == k[0]) return k[1];
  auto it = learned.find(id);
  if (it != learned.end()) return it->second;
  return id.substring(id.lastIndexOf('.') + 1);
}

// ---------------------------------------------------------------- what is playing (AMS)
void onNowPlaying(uint16_t conn, const uint8_t* p, size_t len) {
  if (len < 3 || conn == NO_CONN) return;
  NowPlaying& n = npPhone;
  bool was = n.playing;
  uint8_t entity = p[0], attribute = p[1];
  String value;
  value.concat((const char*)p + 3, len - 3);
  if (entity == 0 && attribute == 0) {
    n.app = plain(value, 16);
  } else if (entity == 0 && attribute == 1) {  // "state,rate,elapsed"
    int a = value.indexOf(','), b = value.indexOf(',', a + 1);
    n.playing = value.toInt() == 1;
    n.rate = a > 0 ? value.substring(a + 1).toFloat() : 1;
    n.elapsed = b > 0 ? value.substring(b + 1).toFloat() : 0;
    n.atMs = millis();
  } else if (entity == 2 && attribute == 0) {
    n.artist = value.length() ? plain(value, 40) : String();
  } else if (entity == 2 && attribute == 2) {
    n.title = value.length() ? plain(value, 64) : String();
  } else if (entity == 2 && attribute == 3) {
    n.duration = value.toFloat();
  } else if (entity == 1 && attribute == 2) {  // shuffle: off, one, all
    n.shuffle = value.toInt() != 0;
    n.modes = true;
  } else if (entity == 1 && attribute == 3) {  // repeat: off, one, all
    n.repeat = constrain((int)value.toInt(), 0, 2);
    n.modes = true;
  } else {
    return;
  }
  n.conn = conn;
  n.changedMs = millis();
  mediaPublish(n, n.playing && !was);
}

// AMS lists the commands the player will take: 7 and 8 are the next repeat and shuffle setting.
void onCommands(uint16_t conn, const uint8_t* p, size_t len) {
  if (conn == NO_CONN) return;
  NowPlaying& n = npPhone;
  n.canRepeat = n.canShuffle = false;
  for (size_t i = 0; i < len; i++) n.canRepeat |= p[i] == 7, n.canShuffle |= p[i] == 8;
  n.conn = conn;
  n.changedMs = millis();
  mediaPublish(n, false);
}

// ---------------------------------------------------------------- ANCS
PhoneEvent pending[24];
int pendingCount = 0;
bool fetching = false;
PhoneEvent current;
uint32_t fetchStartMs = 0;
PhoneReply reply;

// The phone sends the date as "yyyyMMddTHHmmss", in its own local time.
long secondsAgo(const String& date) {
  struct tm t = {};
  if (sscanf(date.c_str(), "%4d%2d%2dT%2d%2d%2d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min,
             &t.tm_sec) != 6)
    return 0;
  t.tm_year -= 1900, t.tm_mon -= 1, t.tm_isdst = -1;
  return (long)(time(nullptr) - mktime(&t));
}

void addNote(const String& appId, const String& title, const String& body, const String& date,
                    bool preexisting) {
  uint32_t color = appColor(appId);
  addMessage(current.uid, appName(appId), title, body, color,
             date.length() >= 13 ? date.substring(9, 11) + ":" + date.substring(11, 13) : String(""));
  // On a call, the iPhone's "dismiss" action means hang up. Only the kinds that are plainly
  // messages are ever acted on; calls (1), "other" (0) and newer kinds stay untouched.
  st.notes[0].clearsOnPhone = current.category >= 2 && current.category <= 11;
  Serial.printf("note: category %u from %s\n", current.category, appId.c_str());
  if (current.category == 1 || current.category == 12) {  // ringing, or in progress
    st.call.uid = current.uid;
    st.call.ringing = current.category == 1;
    st.call.active = current.category == 12;
    st.call.canAccept = st.call.ringing && current.canAccept;
    st.call.canEnd = current.canDecline;
    st.call.who = plain(title, 28);
    st.call.app = appName(appId);
    st.dirty = true;
    storeMessage(st.call.app, title, body);
    return;  // the call screen takes it from here
  }
  // iOS can present an old message as new just after it connects. What was sent minutes before
  // we were listening is not news either.
  if (millis() - phoneSince < 30000 && st.clockFresh && !cfg.manualTime && secondsAgo(date) > 120) preexisting = true;
  if (preexisting) return;  // already on the phone before we connected: no buzz
  if (st.unread < st.noteCount) st.unread++;
  storeMessage(st.notes[0].app, title, body);
  messageCame();
  if (storeQuietApp(appId)) return;
  bool vip = storeImportant(title + " " + body);
  toast(st.notes[0].app + ": " + st.notes[0].title, st.notes[0].body, color);
  st.toast.uid = st.notes[0].uid;
  alert(vip ? Alert::Strong : Alert::Normal, color);
}

// Ask the phone what it calls an app we do not know.
String wanted;  // bundle id being asked about, or ""
uint32_t wantedMs = 0;

void askAppName(const String& id) {
  if (phoneConn == NO_CONN || wanted.length() || learned.count(id) || appName(id) != id.substring(id.lastIndexOf('.') + 1))
    return;
  if (id.length() + 3 > JOB_BYTES) return;
  std::vector<uint8_t> ask;
  ask.push_back(1);  // get app attributes
  for (size_t i = 0; i <= id.length(); i++) ask.push_back(id.c_str()[i]);
  ask.push_back(0);  // display name
  wanted = id;
  wantedMs = millis();
  reply.start();
  queue(Do::Write, phoneConn, ask.data(), ask.size());
}

void onAppName(const std::string& name) {
  String shown = plain(name.c_str(), 12), shortId = wanted.substring(wanted.lastIndexOf('.') + 1);
  if (shown.length()) {
    learned[wanted] = shown;
    String before = plain(shortId, 12);
    for (int i = 0; i < st.noteCount; i++)
      if (st.notes[i].app == before) st.notes[i].app = shown;
    st.dirty = true;
  }
  wanted = "";
}

void onSourceEvent(const uint8_t* p, size_t len) {
  PhoneEvent event;
  if (!phoneEvent(p, len, event)) return;
  if (event.removed) {
    if (event.uid == st.call.uid) st.call = Call(), st.dirty = true;
    removeMessage(event.uid);
    return;
  }
  if (pendingCount == (int)(sizeof(pending) / sizeof(*pending))) {
    std::copy(pending + 1, pending + pendingCount, pending);  // drop the oldest
    pendingCount--;
  }
  pending[pendingCount++] = event;
}

void fetchNext() {
  if (fetching && millis() - fetchStartMs > 3000) fetching = false;
  if (wanted.length() && millis() - wantedMs > 3000) wanted = "";
  if (fetching || wanted.length() || !pendingCount || phoneConn == NO_CONN) return;
  current = pending[0];
  std::copy(pending + 1, pending + pendingCount--, pending);
  uint8_t cmd[] = {0,  // get notification attributes
                   (uint8_t)current.uid, (uint8_t)(current.uid >> 8),
                   (uint8_t)(current.uid >> 16), (uint8_t)(current.uid >> 24),
                   0,               // app id
                   1, 128, 0,       // title, max 128 bytes
                   3, 144, 1,       // message, max 400 bytes
                   5};              // date
  reply.start();
  fetching = true;
  fetchStartMs = millis();
  queue(Do::Write, phoneConn, cmd, sizeof(cmd));
}

// The reply may arrive in several pieces: read again until all of it is here.
void onDataEvent(const uint8_t* p, size_t len) {
  if (!fetching && !wanted.length()) return;
  reply.add(p, len);
  if (wanted.length()) {
    std::string name;
    if (reply.appName(wanted.c_str(), name)) onAppName(name);
    return;
  }
  PhoneNote note;
  if (!reply.note(current.uid, note)) return;
  fetching = false;
  addNote(note.app.c_str(), note.title.c_str(), note.body.c_str(), note.date.c_str(), current.preexisting);
  askAppName(note.app.c_str());
}

// ---------------------------------------------------------------- looking for the phone
void findPhone() {
  if (phoneConn != NO_CONN) return;
  for (auto& l : links)
    if (l.probing) return;  // one at a time
  for (auto& l : links) {
    if (l.conn == NO_CONN || l.bridge || (int32_t)(millis() - l.probeAt) < 0) continue;
    if (l.tries < 250) l.tries++;
    l.probing = true;
    queue(Do::Probe, l.conn);
    return;
  }
}

void onProbed(uint16_t conn, const uint8_t* data, size_t len) {
  Link* l = linkFor(conn, false);
  if (!l || !len) return;
  l->probing = false;
  l->probeAt = millis() + (l->tries < l->limit ? 4000 : 60000);  // quick at first, then once a minute
  if (data[0] == IS_PHONE) {
    if (phoneConn != conn) phoneSince = millis();
    phoneConn = conn;
    if (len >= 8) {
      if (!cfg.manualTime) setClock(data[1] | (data[2] << 8), data[3], data[4], data[5], data[6], data[7]);
      st.clockFresh = true;
    }
    listDevices();
    if (np.conn == conn && np.playing) mediaStarted();  // its track arrived before this did
    fxConnect(true);
  } else if (data[0] == PHONE_NOT_ALLOWED) {
    l->limit = 20;  // give you time to allow notifications on the phone
  } else if (len > 1 && !l->name.length()) {
    String name;
    name.concat((const char*)data + 1, len - 1);
    l->name = deviceName(name);
    listDevices();
  }
}
}  // namespace

void phoneEventCame(Ev type, uint16_t conn, const uint8_t* data, size_t len) {
  switch (type) {
    case Ev::AncsSource: onSourceEvent(data, len); break;
    case Ev::AncsData: onDataEvent(data, len); break;
    case Ev::Probed: onProbed(conn, data, len); break;
    case Ev::NowPlayingInfo: onNowPlaying(conn, data, len); break;
    case Ev::Commands: onCommands(conn, data, len); break;
    case Ev::PhoneTime:
      if (len >= 7 && !cfg.manualTime) setClock(data[0] | (data[1] << 8), data[2], data[3], data[4], data[5], data[6]);
      break;
    default: break;
  }
}

void phonePoll() {
  findPhone();
  fetchNext();
}

void phoneGone() {
  mediaForget(phoneConn);
  phoneConn = NO_CONN;
  st.call = Call();
  fetching = false;
  pendingCount = 0;
  for (int i = st.noteCount - 1; i >= 0; i--)  // its ids only last one connection
    if (st.notes[i].uid < LOCAL_IDS) removeMessage(st.notes[i].uid);
  queue(Do::Drop);
}
}  // namespace ble

using namespace ble;

// The only place a call is ever touched: the buttons on the call screen.
void bleCall(bool accept) {
  if (phoneConn == NO_CONN || !(accept ? st.call.canAccept : st.call.canEnd)) return;
  uint32_t uid = st.call.uid;
  uint8_t cmd[] = {2, (uint8_t)uid, (uint8_t)(uid >> 8), (uint8_t)(uid >> 16), (uint8_t)(uid >> 24),
                   (uint8_t)(accept ? 0 : 1)};
  queue(Do::Write, phoneConn, cmd, sizeof(cmd));
}

void bleDismiss(uint32_t uid) {
  bool onPhone = false;
  for (int i = 0; i < st.noteCount; i++)
    if (st.notes[i].uid == uid) onPhone = st.notes[i].clearsOnPhone;
  if (onPhone && phoneConn != NO_CONN && uid < LOCAL_IDS) {
    uint8_t cmd[] = {2, (uint8_t)uid, (uint8_t)(uid >> 8), (uint8_t)(uid >> 16), (uint8_t)(uid >> 24),
                     1};  // negative action = clear
    queue(Do::Write, phoneConn, cmd, sizeof(cmd));
  }
  removeMessage(uid);
}
