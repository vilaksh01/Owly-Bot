// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "console.h"

#include <Arduino.h>

#include "hal/card.h"
#include "apps/apps.h"
#include "apps/welcome.h"
#include "core/data/cards.h"
#include "core/command.h"
#include "core/owl/friend_card.h"
#include "core/lang.h"
#include "core/music/media.h"
#include "core/owl/pet_rules.h"
#include "core/data/place.h"
#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"
#include "hal/beat.h"
#include "hal/fx.h"
#include "hal/ota.h"
#include "hal/power.h"
#include "hal/recorder.h"
#include "net/ble.h"
#include "net/net.h"
#include "script/script.h"
#include "services/backup.h"
#include "services/alarms.h"
#include "services/friends.h"
#include "services/owl.h"
#include "services/protocol.h"
#include "services/screenshot.h"
#include "services/switch_off.h"
#include "ui/fonts.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static const uint16_t CABLE = 0xFFFE;  // the connection number that messages over USB carry

static bool is(const char* words, const char* wanted) { return !strcmp(words, wanted); }

// What the device knows

static void showState(const char*) {
  int sessions = 0, usage = 0, remotes = 0;
  for (auto& d : st.devices) remotes += d.used && d.media;
  for (auto& s : st.sessions) sessions += s.used;
  for (auto& u : st.usage) usage += u.used;
  Serial.printf("name=%s remotes=%d phone=%d pc=%d sessions=%d usage=%d ask=%d notes=%d heap=%u bat=%d\n", bleName(),
                remotes, st.phone, st.computers, sessions, usage, st.ask.active, st.noteCount, ESP.getFreeHeap(),
                batteryPercent());
}

static void showPower(const char*) { powerRaw(Serial); }

static void showGauge(const char*) { powerReport(Serial); }

static void showMemory(const char*) {
  Serial.printf("mem: internal %u free, %u largest, psram %u free\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram());
}

// Priority, core and the least stack each task has ever had left: the numbers a reliability review
// needs. Tasks that the radio stacks own are looked up by name, and left out when they are not running.
static void showTasks(const char*) {
  static const char* const NAMES[] = {"loopTask", "ble-worker", "lua", "rec", "nimble_host", "btController", "wifi",
                                      "tiT", "sys_evt", "esp_timer", "Tmr Svc", "ipc0", "ipc1", "IDLE0", "IDLE1"};
  Serial.printf("%-12s %4s %4s %10s\n", "task", "prio", "core", "stack left");
  for (const char* name : NAMES) {
    TaskHandle_t h = xTaskGetHandle(name);
    if (!h) continue;
    int core = xTaskGetAffinity(h);
    Serial.printf("%-12s %4u %4s %8u B\n", name, (unsigned)uxTaskPriorityGet(h), core > 1 ? "any" : core ? "1" : "0",
                  (unsigned)uxTaskGetStackHighWaterMark(h));
  }
}

static void showWho(const char*) {
  for (auto& d : st.devices)
    if (d.used)
      Serial.printf("who: conn=%u name=%s phone=%d bridge=%d media=%d target=%d\n", d.conn, d.name.c_str(), d.phone,
                    d.bridge, d.media, d.conn == st.target);
  Serial.printf("who: playing=%d from conn=%u\n", np.playing, np.conn);
}

static void showBonds(const char*) { bleBonds(Serial); }

static void showPlayer(const char*) {
  Serial.printf("player: known=%d modes=%d shuffle=%d/%d repeat=%d/%d conn=%u target=%u\n", (int)mediaKnown(),
                (int)np.modes, (int)np.shuffle, (int)np.canShuffle, (int)np.repeat, (int)np.canRepeat,
                (unsigned)np.conn, (unsigned)st.target);
}

static void showLog(const char*) {
  Serial.printf("script %s running=%d\n%s", scriptName().c_str(), (int)scriptRunning(), scriptLog().c_str());
}

// The screen: reading it and pressing it

static void showTexts(const char*) { uiTexts(Serial); }
static void audit(const char*) { uiAudit(Serial); }
static void panelCheck(const char*) { uiPanelCheck(Serial); }
static void hush(const char*) { uiHush(); }
static void rebuild(const char*) { rebuildPage(); }

static void bench(const char*) {
  disableLoopWDT();  // it opens every screen in one go, which takes longer than the watchdog allows
  uiBench(Serial);
  enableLoopWDT();
}

static void trace(const char* words) {
  if (is(words, "on") || is(words, "off") || is(words, "all")) uiTrace(!is(words, "off"), is(words, "all"));
}

static void shot(const char*) {
  disableLoopWDT();  // sending a picture over USB takes longer than the watchdog allows
  uiScreenshot(Serial);
  enableLoopWDT();
}

static void shotSave(const char*) {
  String problem, name = screenshotNow(problem);
  Serial.println(name.length() ? "shot saved " + name : "shot failed: " + problem);
}

static void sendFile(const char* path) {
  if (strncmp(path, "/Pictures/Screenshots/", 22) || strstr(path, "..")) return;  // screenshots and nothing else
  File f = disk().open(path);
  if (!f) {
    Serial.println("file missing");
    return;
  }
  Serial.printf("FILE %u\n", (unsigned)f.size());
  uint8_t block[512];
  for (size_t n; (n = f.read(block, sizeof(block))) > 0;) Serial.write(block, n);
  Serial.println();
  f.close();
}

static void touch(const char* words) {
  int x, y;
  if (sscanf(words, "%d %d", &x, &y) == 2) uiTouch(x, y);
}

static void press(const char* words) {
  int x, y, ms;
  if (sscanf(words, "%d %d %d", &x, &y, &ms) == 3) uiTouch(x, y, ms);
}

static void drag(const char* words) {
  int x1, y1, x2, y2, hold = 0;
  if (sscanf(words, "%d %d %d %d %d", &x1, &y1, &x2, &y2, &hold) >= 4)
    uiDrag(x1, y1, x2, y2, constrain(hold, 0, 3000));
}

static void tap(const char* words) { uiButton(atoi(words), false); }
static void hold(const char* words) { uiButton(atoi(words), true); }

// Opening things

static void openPage(const char* words) { uiShowPage(atoi(words)); }
static void openPanel(const char*) { uiShowPanel(); }
static void openPowerMenu(const char*) { uiShowPowerMenu(); }
static void openKeys(const char*) { uiShowKeyboard(); }
static void openSplash(const char*) { uiShowSplash(); }
static void openCharge(const char*) { uiShowCharge(); }
static void openDevices(const char*) { uiShowDevices(); }
static void openWelcome(const char*) { welcomeShow(); }
static void openSaver(const char* words) { uiShowSaver(atoi(words)); }
static void openApp(const char* words) { runnerOpen(words); }
static void runScript(const char* words) { scriptRun(words); }

// Trying a setting

static void look(const char* words) {
  int theme, skin;
  if (sscanf(words, "%d %d", &theme, &skin) != 2) return;
  cfg.theme = constrain(theme, 0, 2), cfg.skin = constrain(skin, 0, themeCount() - 1);
  rebuildPage();
}

static void theme(const char* words) {
  cfg.theme = constrain(atoi(words), 0, 2);
  st.dirty = true;
}

static void skin(const char* words) {
  cfg.skin = constrain(atoi(words), 0, themeCount() - 1);
  uiShowPage(0);
}

static void language(const char* words) {
  cfg.lang = constrain(atoi(words), 0, LANGS - 1);
  fontsChoose(cfg.lang);
  rebuildPage();
}

static void appsAs(bool bubbles) {
  cfg.appsLook = bubbles;
  rebuildPage();
}
static void appsBubbles(const char*) { appsAs(true); }
static void appsGrid(const char*) { appsAs(false); }

static void saving(const char* words) { cfg.power = constrain(atoi(words), 0, 3); }

static void wallpaper(const char* words) {
  cfg.wall = atoi(words);
  settingsSave();
  uiShowPage(currentPage());
}

// Lights, sound and the microphone

static void leds(const char*) { fxTest(Serial); }

static void edgeLook(const char* words) {
  static const char* const NAMES[] = {"none", "work", "ask", "yes", "no", "news", "voice", "music", "calm"};
  for (int i = 0; i < 9; i++)
    if (is(words, NAMES[i])) fxShow((edge::Look)i, 10000);
}

static void torch(const char* words) {
  if (is(words, "on") || is(words, "off")) fxTorch(is(words, "on"));
}

static void record(const char*) {
  if (recActive()) recStop();
  else if (!recStart()) Serial.println(recError());
  Serial.printf("recording=%d ms=%u level=%d\n", recActive(), (unsigned)recMillis(), recLevel());
}

static void beat(const char* words) {
  if (is(words, "on") || is(words, "off")) cfg.beatMic = is(words, "on");  // not saved
  beatReport(Serial);
}

static void micSwap(const char*) {
  bool was = beatListening();
  fxHoldAudio(true);
  bool let = !beatListening(), got = micAnswers();
  fxHoldAudio(false);
  Serial.printf("micswap: was=%d let=%d got=%d\n", was, let, got);
}

// Hardware

static void busTest(const char* words) { uiBusTest(Serial, *words ? atoi(words) : 80); }
static void sealCheck(const char*) { updateSelfCheck(); }
static void install(const char*) {
  if (updateInstall()) powerOffNow(true);
}

static void wifi(const char* words) {
  if (is(words, "")) netHotspot();
  else if (is(words, "off")) netOff();
  else if (is(words, "join")) netStation();
  else if (!is(words, "info")) return;
  Serial.printf("wifi: mode=%d name=%s address=%s pin=%s heap=%u\n", (int)netMode(), netName().c_str(),
                netAddress().c_str(), netPin().c_str(), ESP.getFreeHeap());
}

static void media(const char* words) { bleMedia(atoi(words)); }
static void nameComputer(const char* words) { bleRename(st.target, words); }

static void backUp(const char*) { Serial.println(backupSave() ? "backup: saved" : "backup: failed"); }
static void restoreBackup(const char*) {
  Serial.println(backupRestore() ? "restore: done, restart now" : "restore: failed");
}

static void showCard(const char*) { Serial.println(storeSummary()); }

static void noCard(const char*) {
  storePretendNoCard();
  Serial.println("card: ignored until restart");
}

static void cardSpeed(const char* words) {
  uint8_t* block = (uint8_t*)heap_caps_malloc(4096, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!block) {
    Serial.println("sdtest: no memory");
    return;
  }
  int mhz = atoi(words);
  if (mhz) Serial.printf("sdtest: mount at %d MHz = %d\n", mhz, cardMount(mhz));
  File f = disk().open("/owly/sdtest.bin", FILE_WRITE);
  int ok = 0, failed = 0, first = -1;
  uint32_t worst = 0, begin = millis();
  for (int i = 0; f && i < 256 && failed < 4; i++) {
    uint32_t t = millis();
    feedLoopWDT();
    if (f.write(block, 4096) == 4096) {
      ok++;
    } else {
      failed++;
      if (first < 0) first = i;
      f.close();
      f = disk().open("/owly/sdtest.bin", FILE_APPEND);
    }
    worst = max<uint32_t>(worst, millis() - t);
  }
  f.close();
  Serial.printf("sdtest: ok=%d failed=%d first=%d slowest=%u ms total=%u ms type=%d\n", ok, failed, first,
                (unsigned)worst, (unsigned)(millis() - begin), cardType());
  disk().remove("/owly/sdtest.bin");
  free(block);
}

// Questions, times and what is remembered

static void decide(bool allow) {
  Serial.printf("decided %s for %s\n", allow ? "allow" : "deny", st.ask.id.c_str());
  protocolDecide(allow);
}
static void allow(const char*) { decide(true); }
static void deny(const char*) { decide(false); }
static void later(const char*) { protocolLater(); }

static void timer(const char* words) { timerStart(atoi(words)); }

static void alarmNew(const char* words) {
  int hour = 0, minute = 0, days = 0;
  if (sscanf(words, "%d %d %d", &hour, &minute, &days) < 2) return;
  Alarm a;
  a.hour = constrain(hour, 0, 23), a.minute = constrain(minute, 0, 59), a.days = days & 0x7F;
  Serial.printf("alarm %d\n", alarmAdd(a));
}

static void alarmsClear(const char*) {
  while (alarmCount()) alarmRemove(0);
}

static void usageClear(const char*) {
  for (auto& u : st.usage) u = Usage();
  storeUsageChanged();
  storeFlush();
  st.dirty = true;
}

// The owl

static void owlMood(const char* words) { owlForce((Mood)constrain(atoi(words), 0, OWL_MOODS - 1), 30000); }
static void owlLift(const char*) { owlFeel(Moved::Lifted); }
static void owlShake(const char*) { owlFeel(Moved::Shaken); }
static void petName(const char* words) { petNameShow(words); }
static void wear(const char* words) { cfg.wear = constrain(atoi(words), 0, WEARS - 1); }

static void meet(const char* words) {
  cfg.meet = atoi(words) != 0;
  settingsSave();
}

static void friendNear(const char* words) {
  OwlCard card = {};
  String rest = words;
  int space = rest.indexOf(' ');
  strlcpy(card.name, rest.substring(0, space < 0 ? rest.length() : space).c_str(), sizeof(card.name));
  card.wave = space < 0 ? 0 : rest.substring(space + 1).toInt();
  card.skin = 1;
  card.wear = WEAR_CROWN;
  friendsHear(card, -50);
}

static void friendsClear(const char*) { friendsForget(); }

// Made-up content

static void pretendCall(const char* who, bool ringing) {
  st.call = Call();
  st.call.uid = 0xEFFFFFFF;  // no real notification has this number
  st.call.who = who, st.call.app = "Phone";
  st.call.ringing = st.call.canAccept = ringing;
  st.call.active = !ringing, st.call.canEnd = true;
  st.dirty = true;
  if (!ringing) uiShowCall();
}
static void callRing(const char* who) { pretendCall(*who ? who : "Test caller", true); }
static void callOn(const char*) { pretendCall("Test caller", false); }
static void callOff(const char*) {
  st.call = Call();
  st.dirty = true;
}

static void song(const char* title, bool playing) {
  np.playing = np.pretend = playing, np.title = title;
  np.atMs = np.changedMs = millis();
  np.conn = st.target, np.duration = 214, np.elapsed = 42;  // shows on the player of what is connected
  np.modes = true, np.shuffle = 1, np.repeat = 1;
  st.dirty = true;
  Serial.println(playing ? "music on" : "music off");
}
static void musicOn(const char* title) { song(*title ? title : "Test song", true); }
static void musicOff(const char*) { song("", false); }

static void countCards() { Serial.printf("cards: %d\n", cardCount()); }

static void cardAdd(const char* words) {
  for (int i = 0; i < cardTemplates(); i++)
    if ((int)cardTemplate(i).kind == atoi(words)) {
      cardSet(cardCount(), cardFromTemplate(i));
      break;
    }
  st.dirty = true;
}

static void cardFill(const char*) {
  if (cardCount()) {
    Card last = cardAt(cardCount() - 1);
    strlcpy(last.name, "Ada Lovelace", sizeof(last.name));
    strlcpy(last.role, "Programmer", sizeof(last.role));
    strlcpy(last.org, "Analytical Engines", sizeof(last.org));
    strlcpy(last.phone, "+44 20 7946 0000", sizeof(last.phone));
    strlcpy(last.email, "ada@example.org", sizeof(last.email));
    strlcpy(last.url, "example.org/ada", sizeof(last.url));
    cardSet(cardCount() - 1, last);
  }
  countCards();
}

static void cardTest(const char*) {
  int owl = 0;  // the first of the owl's templates
  while (owl < cardTemplates() - 1 && cardTemplate(owl).kind != CardKind::Owl) owl++;
  const struct {
    int from;  // a template
    const char *name, *role, *org;
  } SAMPLES[] = {{1, "Ada Lovelace", "Programmer", "Analytical Engines"},  // a business card
                 {4, "Grace Hopper", "Rear Admiral", "Navy"},              // one with details
                 {12, "Sam Rivera", "Explorer", "Owly club"},              // a name tag
                 {owl, "", "", ""}};
  for (const auto& sample : SAMPLES) {
    Card made = cardFromTemplate(sample.from);
    strlcpy(made.name, sample.name, sizeof(made.name));
    strlcpy(made.role, sample.role, sizeof(made.role));
    strlcpy(made.org, sample.org, sizeof(made.org));
    if (made.kind == CardKind::Contact) {
      strlcpy(made.phone, "+44 20 7946 0000", sizeof(made.phone));
      strlcpy(made.email, "hello@example.org", sizeof(made.email));
      strlcpy(made.url, "example.org", sizeof(made.url));
    }
    cardSet(cardCount(), made);
  }
  countCards();
}

static void cardClear(const char*) {
  while (cardCount()) cardRemove(0);
  countCards();
}

static void demo(const char*) {
  bleSetOn(false);
  cardsHold(), weatherHold();  // pictures use made-up cards and places: keep yours
  st.noteCount = st.unread = 0;
  for (auto& s : st.sessions) s.used = false;
  for (auto& u : st.usage) u.used = false;  // only in memory: nothing is saved over
  st.ask = Ask(), st.call = Call(), st.toast = Toast();
  for (auto& a : st.decks) a = Actions();
  for (auto& c : st.pcs) c = Computer();
  np = NowPlaying();
  st.phone = true, st.dirty = true;
}

static void help(const char*);

static const Command COMMANDS[] = {
    {"help", Takes::Nothing, help, "this list"},

    {"?", Takes::Nothing, showState, "links, sessions, messages, memory and battery"},
    {"power", Takes::Nothing, showPower, "the battery's readings"},
    {"gauge", Takes::Nothing, showGauge, "how the battery percentage is worked out"},
    {"mem", Takes::Nothing, showMemory, "free memory"},
    {"tasks", Takes::Nothing, showTasks, "tasks and the least stack each has had left"},
    {"who", Takes::Nothing, showWho, "what is connected"},
    {"bonds", Takes::Nothing, showBonds, "what is paired"},
    {"player", Takes::Nothing, showPlayer, "what the player on the screen may offer"},
    {"log", Takes::Nothing, showLog, "what the script printed"},

    {"texts", Takes::Nothing, showTexts, "every word on the screen and where it is"},
    {"audit", Takes::Nothing, audit, "words that are cut off or overlap"},
    {"panelcheck", Takes::Nothing, panelCheck, "compare the panel with what should be on it"},
    {"bench", Takes::Nothing, bench, "time every screen"},
    {"trace", Takes::Words, trace, "on, off or all: time what is drawn; all sends unchanged rows too"},
    {"rebuild", Takes::Nothing, rebuild, "build the page again from nothing"},
    {"shot", Takes::Nothing, shot, "a screenshot over USB"},
    {"shot save", Takes::Nothing, shotSave, "a screenshot onto the card"},
    {"file", Takes::Words, sendFile, "PATH: a saved screenshot over USB"},
    {"touch", Takes::Words, touch, "X Y"},
    {"press", Takes::Words, press, "X Y MS: a held touch"},
    {"drag", Takes::Words, drag, "X1 Y1 X2 Y2 [HOLD_MS]"},
    {"tap", Takes::Words, tap, "0, 1 or 2: a button below the screen"},
    {"hold", Takes::Words, hold, "0, 1 or 2: the same, held"},
    {"hush", Takes::Nothing, hush, "take the banner away"},

    {"page", Takes::Words, openPage, "N"},
    {"panel", Takes::Nothing, openPanel, "the control panel"},
    {"powermenu", Takes::Nothing, openPowerMenu, "the power menu"},
    {"keys", Takes::Nothing, openKeys, "the keyboard"},
    {"splash", Takes::Nothing, openSplash, "the starting screen"},
    {"charge", Takes::Nothing, openCharge, "the charging screen"},
    {"devices", Takes::Nothing, openDevices, "the list of devices"},
    {"welcome", Takes::Nothing, openWelcome, "setup again, without erasing anything"},
    {"saver", Takes::Words, openSaver, "1 to 5: a screensaver"},
    {"app", Takes::Words, openApp, "NAME: a Lua app, full screen"},
    {"run", Takes::Words, runScript, "NAME: a Lua script"},

    {"look", Takes::Words, look, "APPEARANCE COLOUR, not saved"},
    {"theme", Takes::Words, theme, "0 to 2: the appearance, not saved"},
    {"skin", Takes::Words, skin, "N: the colour, not saved"},
    {"lang", Takes::Words, language, "0 English to 9 Korean, not saved"},
    {"bubbles", Takes::Nothing, appsBubbles, "Apps as bubbles, not saved"},
    {"grid", Takes::Nothing, appsGrid, "Apps as a grid, not saved"},
    {"saving", Takes::Words, saving, "battery saver: 0 off, 1 auto, 2 gentle, 3 strong, not saved"},
    {"wall", Takes::Words, wallpaper, "N: a wallpaper, 0 is plain. Saved"},

    {"leds", Takes::Nothing, leds, "every side light on for three seconds, and the current they draw"},
    {"edge", Takes::Words, edgeLook, "none, work, ask, yes, no, news, voice, music or calm: the ring of light"},
    {"torch", Takes::Words, torch, "on or off"},
    {"rec", Takes::Nothing, record, "start or stop recording"},
    {"beat", Takes::Maybe, beat, "[on or off]: what the microphone hears of the music"},
    {"micswap", Takes::Nothing, micSwap, "the recorder takes the microphone from the beat listener"},

    {"bustest", Takes::Maybe, busTest, "[MHZ]: the link to the screen"},
    {"sealcheck", Takes::Nothing, sealCheck, "can it tell a real update from a forged one?"},
    {"install", Takes::Nothing, install, "restart into the update that is waiting"},
    {"wifi", Takes::Maybe, wifi, "[join, off or info]: alone, its own network"},
    {"media", Takes::Words, media, "N: a media key, 205 is play and pause"},
    {"name", Takes::Maybe, nameComputer, "[TEXT]: name the computer in use, or forget its name"},
    {"backup", Takes::Nothing, backUp, "your settings to the card"},
    {"restore", Takes::Nothing, restoreBackup, "and back. Restart after it"},
    {"sd", Takes::Nothing, showCard, "the card"},
    {"sdtest", Takes::Maybe, cardSpeed, "[MHZ]: write 1 MB to the card"},
    {"nocard", Takes::Nothing, noCard, "as if there were no card, until a restart"},

    {"allow", Takes::Nothing, allow, "answer the question on the screen"},
    {"deny", Takes::Nothing, deny, "the same, with no"},
    {"later", Takes::Nothing, later, "leave the question to the computer"},
    {"timer", Takes::Words, timer, "SECONDS"},
    {"alarm", Takes::Words, alarmNew, "HH MM [DAYS]: add an alarm"},
    {"alarms clear", Takes::Nothing, alarmsClear, "remove every alarm"},
    {"usage clear", Takes::Nothing, usageClear, "forget every usage reading, on the card too"},

    {"owl", Takes::Words, owlMood, "N: a mood, for 30 seconds"},
    {"owl lift", Takes::Nothing, owlLift, "as if it had been picked up"},
    {"owl shake", Takes::Nothing, owlShake, "as if it had been shaken"},
    {"petname", Takes::Words, petName, "NAME: shown, not saved"},
    {"wear", Takes::Words, wear, "N: try something on, not saved"},
    {"meet", Takes::Words, meet, "0 or 1: meeting other Owlys. Saved"},
    {"friend", Takes::Words, friendNear, "NAME [WAVES]: as if that Owly were heard"},
    {"friends forget", Takes::Nothing, friendsClear, "as if no owl had ever been met"},

    {"call", Takes::Maybe, callRing, "[NAME]: as if a phone were ringing"},
    {"call on", Takes::Nothing, callOn, "as if the call had been answered"},
    {"call off", Takes::Nothing, callOff, "end it"},
    {"music", Takes::Maybe, musicOn, "[TITLE]: as if a song were playing"},
    {"music off", Takes::Nothing, musicOff, "stop it"},
    {"card add", Takes::Words, cardAdd, "KIND: a card from the first template of a kind"},
    {"card fill", Takes::Nothing, cardFill, "sample words on the newest card"},
    {"card test", Takes::Nothing, cardTest, "four sample cards"},
    {"card clear", Takes::Nothing, cardClear, "remove every card"},
    {"demo", Takes::Nothing, demo, "your own content off the screen until a restart"},
};
static const size_t COMMAND_COUNT = sizeof(COMMANDS) / sizeof(COMMANDS[0]);

static void help(const char*) {
  for (const Command& c : COMMANDS) Serial.printf("%-15s %s\n", c.name, c.help);
}

static void obey(const String& line) {
  const char* words = "";
  if (const Command* c = commandFind(COMMANDS, COMMAND_COUNT, line.c_str(), words)) c->run(words);
  else protocolLine(CABLE, line);  // the same JSON lines as over Bluetooth
}

void consolePoll() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      if (line.length()) obey(line);
      line = "";
    } else if (c != '\r' && line.length() < 2000) {
      line += c;
    }
  }
}
