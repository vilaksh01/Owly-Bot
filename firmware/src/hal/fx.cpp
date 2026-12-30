// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/fx.h"

#include "hal/beat.h"
#include "hal/lamps.h"
#include "hal/recorder.h"
#include <M5Unified.h>
#include <esp_system.h>

#include "core/look/colour.h"
#include "core/music/media.h"
#include "core/owl/owl_mind.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/look/theme.h"
#include "hal/power.h"
#include "core/store.h"

struct Rgb {
  uint8_t r = 0, g = 0, b = 0;
  Rgb() {}
  Rgb(uint32_t c) : r(c >> 16), g(c >> 8), b(c) {}
  Rgb(int red, int green, int blue) : r(red), g(green), b(blue) {}
};

// ---- sound: soft mallet/bell chimes, synthesised once and then replayed ----
static const uint32_t RATE = 22050;

struct Strike {  // one note of a chime
  float hz;
  uint16_t atMs, ringMs;
  float level;
};
struct Chime {
  Strike strikes[8];
  int count;
  int16_t* pcm;
  size_t samples;
  const uint8_t* wav;  // your own, from the card
  size_t wavLength;
  bool looked;
};
static const char* const NAMES[] = {"tap", "forward", "back", "notify", "done",
                                    "urgent", "approve", "deny", "connect", "disconnect",
                                    "ring1", "ring2", "ring3", "ring4", "ring5", "alarm"};
enum Sound { S_TAP, S_FORWARD, S_BACK, S_NOTIFY, S_DONE, S_URGENT, S_APPROVE, S_DENY, S_ON, S_OFF,
             S_RING, S_OWN = S_RING + 5, S_COUNT };
// Alarm tones; "My own" is /owly/sounds/alarm.wav from the card.
static const char* const RINGTONES[] = {"Sunrise", "Marimba", "Beacon", "Bells", "Digital", "My own"};
static const int RINGTONE_COUNT = sizeof(RINGTONES) / sizeof(*RINGTONES);
static Chime chimes[S_COUNT] = {
    /* tap     */ {{{1568, 0, 45, 0.35f}}, 1},
    /* forward */ {{{880, 0, 90, 0.30f}, {1319, 35, 130, 0.30f}}, 2},
    /* back    */ {{{1319, 0, 90, 0.30f}, {880, 35, 130, 0.30f}}, 2},
    /* notify  */ {{{1319, 0, 420, 0.55f}, {1976, 110, 560, 0.45f}}, 2},
    /* done    */ {{{1047, 0, 300, 0.45f}, {1568, 90, 480, 0.45f}}, 2},
    /* urgent  */ {{{1760, 0, 260, 0.7f}, {1760, 180, 260, 0.7f}, {2217, 360, 620, 0.7f}}, 3},
    /* approve */ {{{1047, 0, 240, 0.45f}, {1319, 75, 260, 0.45f}, {1568, 150, 300, 0.45f}, {2093, 225, 520, 0.4f}}, 4},
    /* deny    */ {{{784, 0, 220, 0.55f}, {587, 130, 420, 0.55f}}, 2},
    /* on      */ {{{784, 0, 220, 0.4f}, {1175, 80, 240, 0.4f}, {1568, 160, 460, 0.4f}}, 3},
    /* off     */ {{{1175, 0, 220, 0.4f}, {784, 100, 420, 0.4f}}, 2},
    /* sunrise */ {{{523, 0, 700, 0.5f}, {659, 170, 700, 0.5f}, {784, 340, 700, 0.55f}, {1047, 510, 900, 0.6f},
                    {1319, 760, 800, 0.4f}}, 5},
    /* marimba */ {{{784, 0, 260, 0.6f}, {1047, 140, 260, 0.6f}, {880, 280, 260, 0.6f}, {1175, 420, 420, 0.65f},
                    {784, 760, 260, 0.6f}, {1047, 900, 260, 0.6f}, {1319, 1040, 520, 0.65f}}, 7},
    /* beacon  */ {{{1760, 0, 260, 0.7f}, {1760, 180, 260, 0.7f}, {2217, 360, 620, 0.7f}, {1760, 900, 260, 0.7f},
                    {2217, 1080, 620, 0.7f}}, 5},
    /* bells   */ {{{1319, 0, 900, 0.5f}, {1568, 320, 900, 0.5f}, {2093, 640, 900, 0.45f}, {1568, 960, 700, 0.45f}}, 4},
    /* digital */ {{{2093, 0, 90, 0.75f}, {2093, 130, 90, 0.75f}, {2093, 260, 90, 0.75f}, {2093, 390, 90, 0.75f},
                    {2093, 800, 90, 0.75f}, {2093, 930, 90, 0.75f}, {2093, 1060, 90, 0.75f}, {2093, 1190, 90, 0.75f}}, 8},
    /* own     */ {{{1760, 0, 260, 0.7f}, {2217, 300, 500, 0.7f}}, 2},  // if the file is missing
};

// Each note is the pitch with two quieter overtones, every one fading away. They are turned by a small
// rotation each sample instead of calling sin and exp, which made a long tone take a second or more to
// prepare the first time it was played.
static bool synthesise(Chime& c) {
  uint32_t longest = 0;
  for (int i = 0; i < c.count; i++) longest = max<uint32_t>(longest, c.strikes[i].atMs + c.strikes[i].ringMs);
  c.samples = RATE * longest / 1000;
  c.pcm = (int16_t*)ps_calloc(c.samples, sizeof(int16_t));
  if (!c.pcm) return false;
  static const float PITCH[3] = {1.0f, 2.0f, 3.01f}, LOUD[3] = {1.0f, 0.28f, 0.10f};
  for (int i = 0; i < c.count; i++) {
    const Strike& s = c.strikes[i];
    size_t start = RATE * s.atMs / 1000, length = RATE * s.ringMs / 1000;
    float decay = 4.5f / length;  // fades to about 1% by the end
    float sine[3], cosine[3], turnS[3], turnC[3], fade[3], level[3], fadeBy[3];
    for (int k = 0; k < 3; k++) {
      float w = 2 * PI * s.hz * PITCH[k] / RATE;
      sine[k] = 0, cosine[k] = 1, turnS[k] = sinf(w), turnC[k] = cosf(w);
      fade[k] = LOUD[k] * 17000 * s.level, level[k] = 1;
      fadeBy[k] = expf(-decay * (k + 1));  // the overtones fade faster than the pitch
    }
    float attackStep = 1.0f / (0.004f * RATE);
    for (size_t n = 0; n < length && start + n < c.samples; n++) {
      float attack = min(1.0f, n * attackStep);        // no click at the start
      float release = min(1.0f, (length - n) / 200.0f);  // nor at the end
      float body = 0;
      for (int k = 0; k < 3; k++) {
        body += sine[k] * level[k] * fade[k];
        float next = sine[k] * turnC[k] + cosine[k] * turnS[k];
        cosine[k] = cosine[k] * turnC[k] - sine[k] * turnS[k];
        sine[k] = next;
        level[k] *= fadeBy[k];
      }
      float v = c.pcm[start + n] + body * attack * release;
      c.pcm[start + n] = (int16_t)constrain(v, -32000.0f, 32000.0f);
    }
  }
  return true;
}

static uint32_t soundIdleSince = 0;
static bool speakerOn = false;

static bool audioHeld = false;

// The speaker and the microphone share wires: the beat listener lets go before the speaker starts.
static void openSpeaker() {
  if (speakerOn) return;
  beatYield();
  speakerOn = M5.Speaker.begin();
}

// What the owl says for an alert, when it is allowed to speak: its hoots instead of the chimes.
static OwlCall hootFor(Sound which) {
  switch (which) {
    case S_NOTIFY: return OwlCall::Notify;
    case S_DONE: return OwlCall::Done;
    case S_URGENT: return OwlCall::Urgent;
    default: return OwlCall::Count;
  }
}

static void play(Sound which, bool evenIfQuiet = false, uint8_t atLeast = 0) {
  uint8_t level = max<uint8_t>(cfg.sound, atLeast);
  if (!level || ((cfg.quiet || saving() == 2) && !evenIfQuiet)) return;
  Chime& c = chimes[which];
  if (!c.looked) {
    c.looked = true;
    c.wav = storeSound(NAMES[which], c.wavLength);
  }
  size_t hootLength = 0;  // your own sound file on the card comes before the owl's voice
  const int16_t* hoot = !c.wav && cfg.owlSounds && hootFor(which) != OwlCall::Count ? owlVoice(hootFor(which), hootLength) : nullptr;
  if (!c.wav && !hoot && !c.pcm && !synthesise(c)) return;
  if (audioHeld) return;
  openSpeaker();
  static const uint8_t volume[] = {0, 70, 140, 230};
  M5.Speaker.setVolume(volume[level & 3]);
  if (c.wav) M5.Speaker.playWav(c.wav, c.wavLength, 1, 0, true);
  else if (hoot) M5.Speaker.playRaw(hoot, hootLength, OWL_RATE, false, 1, 0, true);
  else M5.Speaker.playRaw(c.pcm, c.samples, RATE, false, 1, 0, true);
  soundIdleSince = millis();
}

static void soundPoll() {
  if (audioHeld) return;
  if (!speakerOn) return;
  if (M5.Speaker.isPlaying()) {
    soundIdleSince = millis();
  } else if (millis() - soundIdleSince > 1500) {
    M5.Speaker.end();  // the amplifier draws power while open
    speakerOn = false;
  }
}

// ---- vibration: alternating on/off durations ----
static uint16_t pattern[8];
static int patternLen = 0, patternAt = 0;
static uint32_t patternNext = 0;
static uint8_t patternLevel = 0;

// The motor at full voltage is harsh: only what must be noticed pushes, the rest ticks.
static uint8_t motorLevel(bool firm) {
  if (cfg.buzz == 1) return firm ? 160 : 140;
  return firm ? 200 : 165;
}

static void buzz(std::initializer_list<uint16_t> seq, bool firm = false, bool evenIfQuiet = false) {
  if (!cfg.buzz || ((cfg.quiet || saving() == 2) && !evenIfQuiet)) return;
  patternLevel = motorLevel(firm);
  patternLen = 0;
  for (auto ms : seq)
    if (patternLen < 8) pattern[patternLen++] = ms;
  patternAt = 0;
  patternNext = millis();
}

// Timed here and not by fxPoll(): opening a screen keeps loop() busy for far longer than a tick,
// and the motor would run all that while.
static const uint32_t TICK_MS = 35;
static void tick(uint32_t ms = TICK_MS) {
  if (!cfg.buzz || cfg.quiet || saving() == 2 || patternLen) return;
  M5.Power.setVibration(motorLevel(false));
  delay(ms);
  M5.Power.setVibration(0);
}

void fxCall(OwlCall call, bool hushed) {
  if (!cfg.owlSounds || cfg.quiet || saving() == 2) return;
  if (cfg.sound && !audioHeld) {
    size_t samples = 0;
    const int16_t* pcm = owlVoice(call, samples);
    if (pcm) {
      openSpeaker();
      static const uint8_t volume[] = {0, 70, 140, 230};
      M5.Speaker.setVolume(volume[hushed ? 1 : cfg.sound & 3]);
      M5.Speaker.playRaw(pcm, samples, OWL_RATE, false, 1, 0, true);
      soundIdleSince = millis();
    }
  }
  if (!cfg.buzz) return;
  patternLevel = motorLevel(false);
  patternLen = owlBuzz(call, pattern, sizeof(pattern) / sizeof(*pattern));
  patternAt = 0;
  patternNext = millis();
}
bool fxBuzzing() { return patternLen > 0; }

void fxBuzzPoll() {
  if (!patternLen || (int32_t)(millis() - patternNext) < 0) return;
  if (patternAt >= patternLen) {
    M5.Power.setVibration(0);
    patternLen = 0;
    return;
  }
  M5.Power.setVibration(patternAt % 2 == 0 ? patternLevel : 0);
  patternNext = millis() + pattern[patternAt++];
}

// ---- lights ----
// Two bars of five, drawn by a task of their own (hal/lamps.cpp) from a copy of what loop() decided: the scene. What
// goes on, and most events, are the same light as the ring on the screen, seen from the bars' places on it.
static const uint32_t LED_RED = 0xFF1030, LED_GREEN = 0x00F050, LED_AQUA = 0x00E0C0, LED_ICE = 0x80A0FF;

enum class Anim { None, Boot, Ring, Fill, Urgent, Converge, Part, Swipe, Tap, Charge, Solid, Sparkle, Sigh };
struct Scene {
  Anim anim = Anim::None;
  Rgb colour;
  uint32_t start = 0, length = 0;
  int value = 0;  // swipe direction, battery percent, or a Look
  edge::Hues hues;  // of an event
  Ambient mood = Ambient::None;
  uint32_t moodSince = 0;
  float progress = 0;
  edge::Hues theme, song, feel;  // feel: the theme in the mood the owl is in
  float pace = 1, light = 1;
  float beat = 1.8f;
  float bright = 0.27f;
  bool torch = false;
  lamp::Lamp torchLight;
  bool on = false;
};
static Scene scene;
static portMUX_TYPE sceneLock = portMUX_INITIALIZER_UNLOCKED;
template <class Change>
static void change(Change what) {
  portENTER_CRITICAL(&sceneLock);
  what(scene);
  portEXIT_CRITICAL(&sceneLock);
}

// Screen colours are softened for the eye; make them pure enough for an LED.
static Rgb vivid(uint32_t rgb) {
  int r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255;
  int low = min(r, min(g, b)), high = max(r, max(g, b));
  if (high - low < 24) return Rgb(rgb);
  int cut = low * 3 / 4, top = high - cut;
  return Rgb((r - cut) * 255 / top, (g - cut) * 255 / top, (b - cut) * 255 / top);
}

static lamp::Lamp wanted[lamp::COUNT];  // the task's own, from here to drawLamps()
// Add light at level 0..1 of a colour as the LED takes it. side 0 is LEDs 0-4, side 1 is 5-9; y: 0 bottom .. 4 top.
static lamp::Lamp& at(int side, int y) { return wanted[side ? 5 + y : 4 - y]; }
static void glow(int side, int y, const Rgb& colour, float level) {
  if (y < 0 || y > 4 || level <= 0) return;
  float l = min(1.0f, level) * sqrtf(min(1.0f, level)) / 255;  // so fades look even to the eye
  lamp::Lamp& to = at(side, y);
  to.r += colour.r * l, to.g += colour.g * l, to.b += colour.b * l;
}
static void both(int y, const Rgb& colour, float level) {
  glow(0, y, colour, level);
  glow(1, y, colour, level);
}
// A soft point at a fractional height, on both bars.
static void dot(float at_, const Rgb& colour, float level, float width = 1.4f) {
  for (int y = 0; y < 5; y++) both(y, colour, level * (1 - fabsf(y - at_) / width));
}

static float ease(float t) { return t * t * (3 - 2 * t); }
static float swell(float t) { return t <= 0 || t >= 1 ? 0 : sinf(t * PI); }

// The side lights' colour: the theme's, or a warm reading lamp for e-paper's black ink.
static uint32_t lampColour() { return paperTheme() ? 0xFFB060 : SIGNAL; }

static void lights(Anim a, uint32_t rgb, uint32_t ms, int value = 0, bool urgent = false) {
  if (!cfg.lights || (!urgent && !lamp::shows(false, cfg.glow, saving(), true))) return;
  uint32_t shown = paperTheme() && rgb == SIGNAL ? lampColour() : rgb;
  edge::Hues hues = edge::huesOf(shown);
  change([&](Scene& to) {
    to.anim = a, to.colour = vivid(shown), to.start = millis(), to.length = ms, to.value = value, to.hues = hues;
  });
}
static bool playing() { return scene.anim != Anim::None; }

// The ring's light where the bars are. `most` keeps what goes on all day below what happens now.
static void ringLights(edge::Look look, float t, const edge::Hues& hues, const edge::Sound& sound, float most) {
  if (edge::lightOver(look, t)) return;
  for (int side = 0; side < 2; side++)
    for (int y = 0; y < 5; y++) {
      edge::Light l = edge::lightAt(look, t, lamp::place(side, y), hues, sound);
      lamp::Lamp add = lamp::of(l.colour, l.strength * most), &to = at(side, y);
      to.r += add.r, to.g += add.g, to.b += add.b;
    }
}

edge::Sound fxSound() {
  edge::Sound sound;
  sound.voice = recLevel() / 255.0f;
  sound.beat = scene.beat;
  uint32_t now = millis();
  beatBands(sound.bass, sound.treble, sound.loud);
  for (int i = 0; i < 5; i++) sound.pulse[i] = beatPulse(now, i * 35);
  return sound;
}

// What the bars do while nothing else happens.
static void moodLights(const Scene& s, uint32_t now) {
  static float calm = 0;  // seconds of breathing, faster or slower with the mood, so a new mood never makes it jump
  static uint32_t before = 0;
  calm += min<uint32_t>(now - before, 40) / 1000.0f * s.pace;
  before = now;
  float t = (now - s.moodSince) / 1000.0f;
  switch (s.mood) {
    case Ambient::Waiting: ringLights(edge::Look::Ask, t, s.theme, {}, 0.95f); break;
    case Ambient::Working: ringLights(edge::Look::Work, t, s.theme, {}, 0.62f); break;
    case Ambient::Music: ringLights(edge::Look::Music, t, s.song, fxSound(), 1); break;
    case Ambient::Recording: {  // red, whatever the theme: the microphone is on. It climbs with your voice
      float loud = recLevel() / 255.0f * 5;
      for (int y = 0; y < 5; y++) both(4 - y, Rgb(LED_RED), 0.30f + 0.05f * sinf(now / 500.0f) + 0.6f * constrain(loud - y, 0.0f, 1.0f));
      break;
    }
    case Ambient::Focus:  // the bars fill as the session goes by, and the light at the top of them breathes
      for (int y = 0; y < 5; y++) {
        float full = constrain(s.progress * 5 - y, 0.0f, 1.0f), here = full < 1 ? 0.25f * (0.5f + 0.5f * sinf(now / 700.0f)) : 0;
        if (full > 0 || y == (int)(s.progress * 5)) both(y, Rgb(LED_AQUA), 0.5f * full + here);
      }
      break;
    case Ambient::LowBattery:
      if (now % 9000 < 700) both(0, Rgb(LED_RED), swell((now % 9000) / 700.0f) * 0.8f);
      break;
    case Ambient::Unread: {  // asleep, with something to read: a heartbeat from the middle every few seconds
      uint32_t m = now % 7000;
      for (int y = 0; y < 5; y++) {
        float late = fabsf(y - 2) * 90, level = max(swell((m - late) / 420.0f), 0.7f * swell((m - late - 480) / 520.0f));
        both(y, vivid(s.theme.stop[0]), level * (1 - fabsf(y - 2) * 0.3f));
      }
      break;
    }
    default: ringLights(edge::Look::Calm, 1 + calm, s.feel, {}, s.light);
  }
}

static void eventLights(const Scene& s, float t, uint32_t now) {
  const Rgb& colour = s.colour;
  switch (s.anim) {
    case Anim::Ring: ringLights((edge::Look)s.value, (now - s.start) / 1000.0f, s.hues, {}, 1); break;
    case Anim::Boot:  // the theme's colours rising, with a bright crest
      for (int side = 0; side < 2; side++)
        for (int y = 0; y < 5; y++) {
          float in = t * 2.2f - y * 0.18f;
          if (in <= 0) continue;
          lamp::Lamp add = lamp::of(edge::flow(lamp::place(side, y) - t * 0.8f, s.theme), ease(min(1.0f, in)) * min(1.0f, (1 - t) * 2.5f));
          lamp::Lamp& to = at(side, y);
          to.r += add.r, to.g += add.g, to.b += add.b;
          glow(side, y, Rgb(255, 255, 255), 0.6f * swell(in / 0.6f));
        }
      break;
    case Anim::Fill: {  // fills to the top, a white glint, then fades
      float level = min(1.0f, t / 0.45f) * 5;
      float fade = t < 0.6f ? 1 : (1 - t) / 0.4f;
      for (int y = 0; y < 5; y++) both(y, colour, min(1.0f, level - y) * fade);
      dot(4, Rgb(150, 150, 150), swell((t - 0.4f) / 0.25f), 1.2f);
      break;
    }
    case Anim::Urgent: {  // the bars take turns, calmly enough not to strobe
      int beat = (int)(t * 5);
      float u = t * 5 - beat;
      for (int y = 0; y < 5; y++) glow(beat % 2, y, colour, swell(u) * (1 - fabsf(y - 2) * 0.12f));
      break;
    }
    case Anim::Converge: {  // two points meet in the middle and bloom
      if (t < 0.5f) {
        float u = ease(t * 2);
        dot(u * 2, colour, 1);
        dot(4 - u * 2, Rgb(LED_ICE), 1);
      } else {
        float u = (t - 0.5f) * 2;
        for (int y = 0; y < 5; y++) both(y, colour, (1 - u) * (1.2f - fabsf(y - 2) * 0.25f));
      }
      break;
    }
    case Anim::Part:  // from the middle outwards, fading
      dot(2 - ease(t) * 2.6f, colour, 1 - t);
      dot(2 + ease(t) * 2.6f, colour, 1 - t);
      break;
    case Anim::Swipe:  // light crosses the device the way your finger went
      for (int k = 0; k < 2; k++) {
        int side = s.value > 0 ? k : 1 - k;  // forward: right bar first, then left
        for (int y = 0; y < 5; y++) glow(side, y, colour, swell((t - k * 0.3f) / 0.7f) * (0.95f - fabsf(y - 2) * 0.25f));
      }
      break;
    case Anim::Solid:
      for (int y = 0; y < 5; y++) both(y, colour, 1);
      break;
    case Anim::Sparkle: {  // each light twinkles on its own beat, and all fade out together
      float fade = t < 0.75f ? 1 : (1 - t) / 0.25f;
      for (int side = 0; side < 2; side++)
        for (int y = 0; y < 5; y++) {
          float phase = fmodf(now / 520.0f + (side * 5 + y) * 0.37f, 1.0f);
          float twinkle = powf(0.5f - 0.5f * cosf(phase * 2 * PI), 4);
          glow(side, y, (y + side) % 2 ? colour : Rgb(0xFFFFFF), twinkle * fade * 0.9f);
        }
      break;
    }
    case Anim::Sigh:  // a slow fall from the top, the way a breath goes out
      dot(4 - ease(t) * 4.2f, colour, 0.55f * (1 - t), 1.8f);
      break;
    case Anim::Tap:  // a drop: from the middle outwards
      for (int y = 0; y < 5; y++) both(y, colour, 0.7f * swell(t * 1.5f - fabsf(y - 2) * 0.22f) * (1 - fabsf(y - 2) * 0.2f));
      break;
    case Anim::Charge: {  // the bars fill to the battery level
      float shown = ease(min(1.0f, t / 0.45f)) * s.value / 20.0f;
      float fade = t < 0.8f ? 1 : (1 - t) / 0.2f;
      for (int y = 0; y < 5; y++) both(y, Rgb(LED_GREEN), min(1.0f, shown - y) * fade);
      int top = min(4, s.value / 20);
      if (t > 0.45f) both(top, Rgb(LED_GREEN), swell(fmodf((t - 0.45f) * 4, 1)) * 0.6f * fade);
      break;
    }
    default: break;
  }
}

// Called by the lamps' task. Whatever changes, the light eases from what it was to what it should be.
static bool drawLamps(lamp::Lamp out[lamp::COUNT]) {
  portENTER_CRITICAL(&sceneLock);
  Scene s = scene;
  portEXIT_CRITICAL(&sceneLock);
  static uint32_t before = 0;
  uint32_t now = millis();
  float ms = min<uint32_t>(now - before, 40);
  before = now;
  for (auto& l : wanted) l = lamp::Lamp();
  bool event = s.anim != Anim::None && now - s.start < s.length && (!s.torch || s.anim == Anim::Urgent);
  bool over = s.anim == Anim::Tap || s.anim == Anim::Swipe;  // these play on top of what goes on
  if (s.on && !s.torch && (!event || over)) moodLights(s, now);
  if (event) eventLights(s, (float)(now - s.start) / s.length, now);
  float most = 0;
  bool quick = event || s.mood == Ambient::Music;
  for (int i = 0; i < lamp::COUNT; i++) {
    lamp::Lamp& w = wanted[i];
    w = s.torch && !event ? s.torchLight : lamp::Lamp(min(w.r, 1.0f) * s.bright, min(w.g, 1.0f) * s.bright, min(w.b, 1.0f) * s.bright);
    out[i] = lamp::towards(out[i], w, ms, quick ? 12 : 60, quick ? 45 : 180);
    most = max(most, max(out[i].r, max(out[i].g, out[i].b)));
  }
  return event || s.on || s.torch || most > 0.001f;
}

// A saver turns off every light that is only for show (lamp::shows). What you must not miss still shows: an alarm, a low battery, the
bool fxTorchOn() { return scene.torch; }
void fxTorch(bool on) {
  uint32_t rgb = (uint32_t)cfg.torch[0] << 16 | (uint32_t)cfg.torch[1] << 8 | cfg.torch[2];
  float level = cfg.torchLevel / 100.0f;
  lamp::Lamp light = lamp::torch(rgb, saving() == 2 ? min(level, 0.35f) : saving() ? min(level, 0.6f) : level);
  change([&](Scene& to) { to.torch = on, to.torchLight = light; });
}

static bool screenLit = false;
void fxScreen(bool lit) { screenLit = lit; }

static bool ambientAllowed() {
  if (!cfg.lights) return false;
  if (scene.mood == Ambient::LowBattery || scene.mood == Ambient::Recording) return true;
  return lamp::shows(scene.mood == Ambient::None, cfg.glow, saving(), screenLit);
}

static bool boosted = false;
static int feeling = OWL_AWAKE;
void fxFeel(int moodNow) { feeling = moodNow; }

static void lightsPoll() {
  static uint32_t themeOf = 1;
  static int feltOf = -1;
  static String titleOf = "-";
  uint32_t now = millis();
  if (playing() && now - scene.start >= scene.length) change([](Scene& s) { s.anim = Anim::None; });
  if (themeOf != lampColour() || feltOf != feeling) {
    themeOf = lampColour(), feltOf = feeling;
    lamp::Feeling felt = lamp::feelingOf((Mood)feeling);
    edge::Hues hues = edge::huesOf(themeOf), feel = felt.colour ? edge::huesOf(felt.colour) : hues;
    change([&](Scene& s) { s.theme = hues, s.feel = feel, s.pace = felt.pace, s.light = felt.light; });
  }
  if (titleOf != np.title) {  // each song has colours, and a groove, of its own
    titleOf = np.title;
    uint32_t seed = 2166136261u;
    for (char c : np.title) seed = (seed ^ (uint8_t)c) * 16777619u;
    edge::Hues hues = edge::huesOf(oklchToRgb(0.66f, 0.22f, seed % 360));
    float beat = 1.6f + (seed >> 9) % 9 * 0.1f;  // 96 to 156 beats a minute
    change([&](Scene& s) { s.song = hues, s.beat = beat; });
  }
  static int saver = 0;
  if (saver != saving()) {
    saver = saving();
    if (scene.torch) fxTorch(true);  // as bright as is allowed now
  }
  bool on = ambientAllowed();
  float bright = cfg.lights == 1 ? 0.27f : 0.55f;  // at full strength they glare across a desk
  change([&](Scene& s) { s.on = on, s.bright = bright; });
  if (on || playing() || scene.torch) {
    if (!boosted) M5.Power.setExtOutput(boosted = true);
    if (lampsDark()) lampsWake();
  } else if (boosted && lampsDark() && !cableIn()) {
    M5.Power.setExtOutput(boosted = false);  // the booster that feeds them draws current even when they are dark
  }
}

// ---- events ----
// The motor is switched by the power chip, which carries on through a restart of the
// processor: left on, it would buzz until something switched it off.
static void motorOff() { M5.Power.setVibration(0); }

static void (*wakeScreen)() = nullptr;
void fxBegin(void (*wake)()) {
  wakeScreen = wake;
  motorOff();
  esp_register_shutdown_handler(motorOff);  // runs before any restart we ask for
  M5.Power.setExtOutput(boosted = true);  // 5 V for the side lights
  lampsBegin(drawLamps);
}

// An alarm clock that stays silent because the volume was down has failed, so this one plays
// at medium volume or above and buzzes even in quiet mode.
static bool alarmOn = false;
static uint32_t alarmNext = 0, alarmSince = 0;

int fxRingtoneCount() { return RINGTONE_COUNT; }
const char* fxRingtoneName(int i) { return RINGTONES[i >= 0 && i < RINGTONE_COUNT ? i : 0]; }

// Plays the chosen tone at the alarm's volume, `of` 100.
static void ringOnce(int of) {
  static const uint8_t volume[] = {120, 185, 255};
  Sound which = (Sound)(S_RING + min<int>(cfg.ringtone, RINGTONE_COUNT - 1));
  play(which, true, 2);  // sets the ordinary volume, which the next line replaces
  if (speakerOn) M5.Speaker.setVolume(volume[cfg.alarmVolume % 3] * of / 100);
}

void fxRingtonePreview() { ringOnce(100); }

static void alarmPoll() {
  if (!alarmOn || (int32_t)(millis() - alarmNext) < 0) return;
  alarmNext = millis() + 2200;
  uint32_t since = millis() - alarmSince;
  ringOnce(cfg.gentle && since < 30000 ? 30 + since * 70 / 30000 : 100);
  if (cfg.buzz) buzz({400, 200, 400}, true, true);
  lights(Anim::Urgent, SIGNAL, 1600, 0, true);
}

void fxAlarm(bool on) {
  alarmOn = on;
  alarmNext = alarmSince = millis();
  if (on) return;
  if (speakerOn) M5.Speaker.stop();
  patternLen = 0;
  M5.Power.setVibration(0);
  change([](Scene& to) { to.anim = Anim::None; });
}

void fxPoll() {
  beatPoll(scene.mood == Ambient::Music && cfg.beatMic && cfg.vibes && ambientAllowed() && !audioHeld && !alarmOn && !speakerOn);
  alarmPoll();
  soundPoll();
  fxBuzzPoll();
  lightsPoll();
}

void fxHoldAudio(bool held) {
  beatYield();  // the recorder and the player need the microphone and speaker for themselves, and a moment to let go
  if (held && speakerOn) {
    M5.Speaker.stop();
    M5.Speaker.end();
    speakerOn = false;
  }
  audioHeld = held;
  if (!held) M5.Speaker.end();
}

void fxBoot() {
  if (cfg.owlSounds && cfg.sound && !cfg.quiet && !audioHeld) fxCall(OwlCall::Hello);  // the owl says hello
  else play(S_ON);
  lights(Anim::Boot, SIGNAL, 1900);
}

void alert(Alert level, uint32_t color) {
  if (level == Alert::Strong) {
    play(S_URGENT, true);
    buzz({250, 100, 250, 100, 350}, true, true);
    lights(Anim::Urgent, color ? color : LED_RED, 2400, 0, true);
  } else if (level == Alert::Normal) {
    play(S_NOTIFY);
    buzz({90, 80, 90}, true);
    lights(Anim::Ring, color ? color : lampColour(), 1600, (int)edge::Look::News);
  } else {
    play(S_DONE);
    buzz({70});
    lights(Anim::Fill, color ? color : lampColour(), 1100);
  }
  if (level != Alert::Strong) fxShowEdge(edge::Look::News, color ? color : lampColour());
  if (level == Alert::Strong || saving() < 2) wakeScreen();  // max saver: only urgent lights the screen
}

void fxTap() {
  play(S_TAP);
  tick();
  if (!playing()) lights(Anim::Tap, LED_ICE, 420);
}

void fxPage(int direction) {
  play(direction > 0 ? S_FORWARD : S_BACK);
  lights(Anim::Swipe, SIGNAL, 420, direction);
}

void fxDecision(bool allowed) {
  fxShowEdge(allowed ? edge::Look::Yes : edge::Look::No, 0);
  if (allowed) {
    play(S_APPROVE);
    buzz({60, 60, 160});
    lights(Anim::Ring, LED_GREEN, 1300, (int)edge::Look::Yes);  // as the ring on the screen does
  } else {
    play(S_DENY);
    buzz({120, 80, 120});
    lights(Anim::Ring, LED_RED, 1000, (int)edge::Look::No);
  }
}

void fxConnect(bool on) {
  if (on) {
    play(S_ON);
    if (scene.anim != Anim::Boot) lights(Anim::Converge, SIGNAL, 900);
  } else {
    play(S_OFF);
    lights(Anim::Part, SIGNAL, 700);
  }
}

void fxReact(int moodNow) {
  switch (moodNow) {
    case OWL_HAPPY: lights(Anim::Part, SIGNAL, 800); buzz({14}); break;
    case OWL_SURPRISED: lights(Anim::Tap, SIGNAL, 500); buzz({20}); break;
    case OWL_LOVE: lights(Anim::Converge, 0xFF4F9A, 1100); buzz({16, 90, 16}); break;
    case OWL_SAD: lights(Anim::Sigh, LED_ICE, 1800); break;
    case OWL_LOW: lights(Anim::Sigh, LED_RED, 2000, 0, true); buzz({24, 140, 24}); break;  // urgent: shows even when saving
    case OWL_FULL: lights(Anim::Sparkle, LED_GREEN, 2200); buzz({14, 70, 14, 70, 14}); break;
    default: break;
  }
}

void fxCharge(int percent) {
  play(S_ON);
  buzz({60});
  lights(Anim::Charge, LED_GREEN, 2500, percent);
}

void fxAmbient(Ambient m) {
  if (m != scene.mood) change([&](Scene& s) { s.mood = m, s.moodSince = millis(); });
}

static edge::Look edgeLook = edge::Look::None;  // a moment that plays over whatever goes on
static edge::Hues edgeHues;
static uint32_t edgeSince = 0, edgeLasts = 0;
void fxShowEdge(edge::Look look, uint32_t colour, uint32_t ms) {
  edgeLook = look, edgeHues = edge::huesOf(colour), edgeSince = millis(), edgeLasts = ms ? ms : 1600;
}
void fxShow(edge::Look look, uint32_t ms) {
  uint32_t colour = look == edge::Look::Music ? scene.song.stop[0] : lampColour();
  fxShowEdge(look, colour, ms);
  if (look == edge::Look::None) change([](Scene& to) { to.anim = Anim::None; });
  else lights(Anim::Ring, colour, ms, (int)look);
}
edge::Look fxEdge(edge::Hues& hues, uint32_t& since) {
  if (edgeLook != edge::Look::None && millis() - edgeSince < edgeLasts) {
    hues = edgeHues, since = edgeSince;
    return edgeLook;
  }
  edgeLook = edge::Look::None;
  hues = scene.mood == Ambient::Music ? scene.song : scene.theme, since = scene.moodSince;
  return scene.mood == Ambient::Waiting     ? edge::Look::Ask
         : scene.mood == Ambient::Working   ? edge::Look::Work
         : scene.mood == Ambient::Recording ? edge::Look::Voice
         : scene.mood == Ambient::Music     ? edge::Look::Music
                                            : edge::Look::None;
}
void fxProgress(float done) { change([&](Scene& s) { s.progress = done; }); }

void fxTone(uint32_t hz, uint32_t ms) {
  if (audioHeld || !cfg.sound) return;
  openSpeaker();
  static const uint8_t volume[] = {0, 70, 140, 230};
  M5.Speaker.setVolume(volume[cfg.sound & 3]);
  M5.Speaker.tone(constrain(hz, 100u, 8000u), min<uint32_t>(ms, 3000));
  soundIdleSince = millis();
}

void fxBuzz(uint32_t ms) {
  if (ms <= TICK_MS) tick(ms);
  else buzz({(uint16_t)min<uint32_t>(ms, 1000)});
}

void fxLight(uint32_t rgb, uint32_t ms) {
  if (ms) lights(Anim::Solid, rgb, min<uint32_t>(ms, 60000), 0, true);
  else change([](Scene& to) { to.anim = Anim::None; });
}

void fxTest(Stream& out) {
  out.printf("leds: setting=%u glow=%s saver=%d 5V-output=%d draw=%u us\n", cfg.lights, cfg.glow == 2 ? "off" : cfg.glow ? "on" : "auto", saving(),
             (int)M5.Power.getExtOutput(), (unsigned)lampsMicros());
  fxLight(0xFFFFFF, 3000);
}
