// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/fx.h"

#include <Adafruit_NeoPixel.h>

#include "hal/board.h"
#include "hal/beat.h"
#include <M5Unified.h>
#include <esp_system.h>

#include "core/media.h"
#include "core/owl_mind.h"
#include "core/settings.h"
#include "apps/apps.h"
#include "core/store.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

using board::LED_COUNT;
using board::LED_PIN;
struct Rgb {
  uint8_t r = 0, g = 0, b = 0;
  Rgb() {}
  Rgb(uint32_t c) : r(c >> 16), g(c >> 8), b(c) {}
  Rgb(int red, int green, int blue) : r(red), g(green), b(blue) {}
  Rgb scaled(float k) const { return Rgb(int(r * k), int(g * k), int(b * k)); }
  void operator+=(const Rgb& o) {
    r = min(255, r + o.r);
    g = min(255, g + o.g);
    b = min(255, b + o.b);
  }
};
static Rgb blend(const Rgb& a, const Rgb& b, int t) {  // t: 0 = a, 255 = b
  return Rgb(a.r + (b.r - a.r) * t / 255, a.g + (b.g - a.g) * t / 255, a.b + (b.b - a.b) * t / 255);
}
static Rgb leds[LED_COUNT];
static Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
static void showLeds() {
  for (int i = 0; i < LED_COUNT; i++) strip.setPixelColor(i, leds[i].r, leds[i].g, leds[i].b);
  strip.show();
}
static void darkLeds() {
  for (auto& l : leds) l = Rgb();
}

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
// Two bars of five, in the theme's colour like the screen, pushed to full saturation because
// LEDs wash pastels out. Green only for charging.
static const uint32_t LED_RED = 0xFF1030, LED_GREEN = 0x00F050, LED_AQUA = 0x00E0C0, LED_ICE = 0x80A0FF;

enum class Anim { None, Boot, Message, Fill, Urgent, Fall, Converge, Part, Swipe, Tap, Charge, Solid, Sparkle, Sigh };
static Anim anim = Anim::None;
static Rgb animColor;
static uint32_t animStart = 0, animLength = 0;
static int animValue = 0;  // swipe direction, or battery percent
static Ambient mood = Ambient::None;
static float progress = 0;
static bool lit = false;

// side 0 is LEDs 0-4, side 1 is LEDs 5-9; the chain runs as a ring. y: 0 bottom .. 4 top.
static Rgb& at(int side, int y) { return leds[side ? 5 + y : 4 - y]; }

// Screen colours are softened for the eye; make them pure enough for an LED.
static Rgb vivid(uint32_t rgb) {
  int r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255;
  int low = min(r, min(g, b)), high = max(r, max(g, b));
  if (high - low < 24) return Rgb(rgb);
  int cut = low * 3 / 4, top = high - cut;
  return Rgb((r - cut) * 255 / top, (g - cut) * 255 / top, (b - cut) * 255 / top);
}

// Add light at level 0..1; squared, so fades look even to the eye.
static void glow(int side, int y, const Rgb& colour, float level) {
  if (y < 0 || y > 4 || level <= 0) return;
  float l = min(1.0f, level);
  at(side, y) += colour.scaled(l * sqrtf(l));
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
static uint32_t lamp() { return paperTheme() ? 0xFFB060 : SIGNAL; }

static void lights(Anim a, uint32_t rgb, uint32_t ms, int value = 0, bool urgent = false) {
  if (!cfg.lights || (saving() && !urgent)) return;
  anim = a;
  animColor = vivid(paperTheme() && rgb == SIGNAL ? lamp() : rgb);
  animStart = millis();
  animLength = ms;
  animValue = value;
}

// Colours drawn from the track's name, so each song has its own, drifting along the bars to a beat. The
// phone does not send the sound, only its name: without the microphone the pulse is a groove, not the audio.
static Rgb hue(float degrees, float level) {
  float h = fmodf(degrees, 360.0f) / 60.0f, f = h - floorf(h), q = 1 - f;
  float r = 0, g = 0, b = 0;
  switch ((int)h % 6) {
    case 0: r = 1, g = f; break;
    case 1: r = q, g = 1; break;
    case 2: g = 1, b = f; break;
    case 3: g = q, b = 1; break;
    case 4: r = f, b = 1; break;
    default: r = 1, b = q; break;
  }
  return Rgb(((int)(r * 255 * level) << 16) | ((int)(g * 255 * level) << 8) | (int)(b * 255 * level));
}

static void musicLights(uint32_t now) {
  uint32_t seed = 2166136261u;
  for (char c : np.title) seed = (seed ^ (uint8_t)c) * 16777619u;
  float base = seed % 360, beat = 1.6f + (seed >> 9) % 9 * 0.1f;  // 96 to 156 beats a minute
  float t = now / 1000.0f;
  float bass = 0, treble = 0, loud = 0;
  beatBands(bass, treble, loud);
  bool heard = beatPulse(now) >= 0;  // the microphone has the beat: otherwise a groove of the song's own
  // Heard: the left bars follow the bass and the right the treble, each beat climbs them, and the
  // colour leans warm for a deep sound and cool for a bright one. Calm music is softer, loud music whiter on the beat.
  float lean = (treble - bass) * 70;
  float calm = 0.55f + 0.45f * loud;
  for (int side = 0; side < 2; side++)
    for (int y = 0; y < 5; y++) {
      float level;
      Rgb colour;
      if (heard) {
        float band = min(1.0f, (side ? treble : bass) * 1.5f);
        float bar = constrain(band * 5 - y, 0.0f, 1.0f);  // how much of this bar's height the sound reaches
        float pulse = beatPulse(now, y * 35);
        level = (0.05f + 0.4f * bar + 0.55f * pulse) * calm;
        colour = blend(hue(base + lean + y * 22 + side * 40 + sinf(t * 0.35f) * 20, 1), Rgb(255, 255, 255), (uint8_t)(pulse * loud * 80));
      } else {
        float wave = 0.5f + 0.5f * sinf(t * beat * 2 * PI - y * 0.9f + side * 1.7f);
        level = 0.06f + 0.5f * powf(wave, 3);  // short bright pulses with a dim glow between
        colour = hue(base + y * 24 + side * 50 + sinf(t * 0.35f) * 30, 1);
      }
      glow(side, y, colour, level);
    }
}

static void frame(float t, uint32_t now) {
  switch (anim) {
    case Anim::Boot:  // the brand colour rising, with a bright crest
      for (int y = 0; y < 5; y++) {
        float wave = ease(min(1.0f, t * 2.2f - y * 0.18f));
        if (t * 2.2f - y * 0.18f <= 0) continue;
        Rgb c = blend(vivid(lamp()), Rgb(LED_ICE), (uint8_t)(swell(t) * 70));
        both(y, c, wave * min(1.0f, (1 - t) * 2.5f));
      }
      break;
    case Anim::Message:  // two comets rise, one after the other, in the app's colour
      for (int k = 0; k < 2; k++) {
        float u = (t - k * 0.38f) / 0.62f;
        if (u <= 0 || u >= 1) continue;
        float head = ease(u) * 8 - 1;
        for (int y = 0; y < 5; y++) {
          float behind = head - y;
          if (behind >= -0.8f) both(y, animColor, behind < 0 ? 1 + behind : 1 - behind / 3.2f);
        }
      }
      break;
    case Anim::Fill: {  // fills to the top, a white glint, then fades
      float level = min(1.0f, t / 0.45f) * 5;
      float fade = t < 0.6f ? 1 : (1 - t) / 0.4f;
      for (int y = 0; y < 5; y++) both(y, animColor, min(1.0f, level - y) * fade);
      dot(4, Rgb(150, 150, 150), swell((t - 0.4f) / 0.25f), 1.2f);
      break;
    }
    case Anim::Urgent: {  // the bars take turns, calmly enough not to strobe
      int beat = (int)(t * 5);
      float u = t * 5 - beat;
      for (int y = 0; y < 5; y++) glow(beat % 2, y, animColor, swell(u) * (1 - fabsf(y - 2) * 0.12f));
      break;
    }
    case Anim::Fall:  // drains from the top: no
      for (int y = 0; y < 5; y++) both(y, animColor, swell((t * 1.7f - (4 - y) * 0.14f)));
      break;
    case Anim::Converge: {  // two points meet in the middle and bloom
      if (t < 0.5f) {
        float u = ease(t * 2);
        dot(u * 2, animColor, 1);
        dot(4 - u * 2, Rgb(LED_ICE), 1);
      } else {
        float u = (t - 0.5f) * 2;
        for (int y = 0; y < 5; y++) both(y, animColor, (1 - u) * (1.2f - fabsf(y - 2) * 0.25f));
      }
      break;
    }
    case Anim::Part:  // from the middle outwards, fading
      dot(2 - ease(t) * 2.6f, animColor, 1 - t);
      dot(2 + ease(t) * 2.6f, animColor, 1 - t);
      break;
    case Anim::Swipe:  // light crosses the device the way your finger went
      for (int k = 0; k < 2; k++) {
        int side = animValue > 0 ? k : 1 - k;  // forward: right bar first, then left
        float level = swell((t - k * 0.3f) / 0.7f);
        for (int y = 1; y <= 3; y++) glow(side, y, animColor, level * (y == 2 ? 0.9f : 0.6f));
      }
      break;
    case Anim::Solid:
      for (int y = 0; y < 5; y++) both(y, animColor, 1);
      break;
    case Anim::Sparkle: {  // each light twinkles on its own beat, and all fade out together
      float fade = t < 0.75f ? 1 : (1 - t) / 0.25f;
      for (int side = 0; side < 2; side++)
        for (int y = 0; y < 5; y++) {
          float phase = fmodf(now / 520.0f + (side * 5 + y) * 0.37f, 1.0f);
          float twinkle = powf(0.5f - 0.5f * cosf(phase * 2 * PI), 4);
          glow(side, y, (y + side) % 2 ? animColor : Rgb(0xFFFFFF), twinkle * fade * 0.9f);
        }
      break;
    }
    case Anim::Sigh:  // a slow fall from the top, the way a breath goes out
      dot(4 - ease(t) * 4.2f, animColor, 0.55f * (1 - t), 1.8f);
      break;
    case Anim::Tap:
      both(2, animColor, swell(t) * 0.7f);
      break;
    case Anim::Charge: {  // the bars fill to the battery level
      float shown = ease(min(1.0f, t / 0.45f)) * animValue / 20.0f;
      float fade = t < 0.8f ? 1 : (1 - t) / 0.2f;
      for (int y = 0; y < 5; y++) both(y, Rgb(LED_GREEN), min(1.0f, shown - y) * fade);
      int top = min(4, animValue / 20);
      if (t > 0.45f) both(top, Rgb(LED_GREEN), swell(fmodf((t - 0.45f) * 4, 1)) * 0.6f * fade);
      break;
    }
    default:
      if (mood == Ambient::Waiting) {  // slow amber breathing: something needs you
        float b = 0.25f + 0.75f * (0.5f - 0.5f * cosf(now / 3200.0f * 2 * PI));
        for (int y = 0; y < 5; y++) both(y, vivid(lamp()), b * (1 - fabsf(y - 2) * 0.13f));
      } else if (mood == Ambient::Working) {  // a quiet wave of aqua and violet drifting up
        for (int y = 0; y < 5; y++) {
          float w = 0.5f - 0.5f * cosf((now / 2400.0f - y / 5.0f) * 2 * PI);
          both(y, vivid(lamp()), 0.04f + 0.34f * w);  // one colour, flowing
        }
      } else if (mood == Ambient::Recording) {  // a steady red light: the microphone is on
        float b = 0.45f + 0.2f * sinf(now / 500.0f);
        both(4, Rgb(LED_RED), b);
      } else if (mood == Ambient::Focus) {  // the bars fill as the session goes by
        for (int y = 0; y < 5; y++) both(y, Rgb(LED_AQUA), 0.55f * min(1.0f, max(0.0f, progress * 5 - y)));
      } else if (mood == Ambient::Music) {
        musicLights(now);
      } else if (mood == Ambient::LowBattery) {
        if (now % 9000 < 500) both(0, Rgb(LED_RED), swell((now % 9000) / 500.0f) * 0.8f);
      } else if (mood == Ambient::None) {  // awake and calm: the theme colour, breathing slowly
        float b = 0.34f + 0.08f * sinf(now / 900.0f);
        for (int y = 0; y < 5; y++) both(y, vivid(lamp()), b - fabsf(y - 2) * 0.05f);
      } else {  // unread while asleep: a violet heartbeat every few seconds
        uint32_t m = now % 7000;
        float b = max(swell(m / 260.0f), m > 340 ? swell((m - 340) / 300.0f) * 0.7f : 0.0f);
        both(2, vivid(lamp()), b);
      }
  }
}

static bool glowing() { return cfg.glow != 2 && (cfg.glow == 1 || !saving()) && uiScreenOn(); }

static bool ambientAllowed() {
  if (!cfg.lights) return false;
  if (mood == Ambient::None) return glowing();
  return !saving() || mood == Ambient::LowBattery || mood == Ambient::Recording;
}

static bool boosted = false;

static void lightsPoll() {
  static uint32_t lastFrame = 0;
  uint32_t now = millis();
  if (now - lastFrame < 20) return;
  lastFrame = now;
  if (anim != Anim::None && now - animStart >= animLength) anim = Anim::None;
  if (anim == Anim::None && !ambientAllowed()) {
    if (lit) {
      darkLeds();
      showLeds();
      lit = false;
    }
    // The booster that feeds them draws current even when they are dark.
    if (boosted && !cableIn()) M5.Power.setExtOutput(boosted = false);
    return;
  }
  if (!boosted) M5.Power.setExtOutput(boosted = true);
  darkLeds();
  frame(anim == Anim::None ? 0 : (float)(now - animStart) / animLength, now);
  strip.setBrightness(cfg.lights == 1 ? 70 : 140);  // at full strength they glare across a desk
  showLeds();
  lit = true;
}

// ---- events ----
// The motor is switched by the power chip, which carries on through a restart of the
// processor: left on, it would buzz until something switched it off.
static void motorOff() { M5.Power.setVibration(0); }

void fxBegin() {
  motorOff();
  esp_register_shutdown_handler(motorOff);  // runs before any restart we ask for
  M5.Power.setExtOutput(boosted = true);  // 5 V for the side lights
  strip.begin();
  strip.show();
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
  anim = Anim::None;
}

void fxPoll() {
  beatPoll(mood == Ambient::Music && cfg.beatMic && cfg.vibes && ambientAllowed() && !audioHeld && !alarmOn && !speakerOn);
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
    lights(Anim::Message, color ? color : lamp(), 1500);
  } else {
    play(S_DONE);
    buzz({70});
    lights(Anim::Fill, color ? color : lamp(), 1100);
  }
  if (level != Alert::Strong) fxShowEdge(edge::Look::News, color ? color : lamp());
  if (level == Alert::Strong || saving() < 2) uiWake();  // max saver: only urgent lights the screen
}

void fxTap() {
  play(S_TAP);
  tick();
  if (anim == Anim::None) lights(Anim::Tap, LED_ICE, 220);
}

void fxPage(int direction) {
  play(direction > 0 ? S_FORWARD : S_BACK);
  lights(Anim::Swipe, SIGNAL, 360, direction);
}

void fxDecision(bool allowed) {
  fxShowEdge(allowed ? edge::Look::Yes : edge::Look::No, 0);
  if (allowed) {
    play(S_APPROVE);
    buzz({60, 60, 160});
    lights(Anim::Fill, LED_GREEN, 1000);  // the ring on the screen rises in green with it
  } else {
    play(S_DENY);
    buzz({120, 80, 120});
    lights(Anim::Fall, LED_RED, 800);
  }
}

void fxConnect(bool on) {
  if (on) {
    play(S_ON);
    if (anim != Anim::Boot) lights(Anim::Converge, SIGNAL, 900);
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

static uint32_t moodSince = 0;
void fxAmbient(Ambient m) {
  if (m != mood) moodSince = millis();
  mood = m;
}

static edge::Look edgeLook = edge::Look::None;  // a moment that plays over whatever goes on
static uint32_t edgeColour = 0, edgeSince = 0, edgeLasts = 0;
void fxShowEdge(edge::Look look, uint32_t colour, uint32_t ms) {
  edgeLook = look, edgeColour = colour, edgeSince = millis(), edgeLasts = ms ? ms : 1600;
}
edge::Look fxEdge(uint32_t& colour, uint32_t& since) {
  if (edgeLook != edge::Look::None && millis() - edgeSince < edgeLasts) {
    colour = edgeColour, since = edgeSince;
    return edgeLook;
  }
  edgeLook = edge::Look::None;
  colour = SIGNAL, since = moodSince;
  return mood == Ambient::Waiting     ? edge::Look::Ask
         : mood == Ambient::Working   ? edge::Look::Work
         : mood == Ambient::Recording ? edge::Look::Voice
                                      : edge::Look::None;
}
void fxProgress(float done) { progress = done; }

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
  else anim = Anim::None;
}

void fxTest(Stream& out) {
  out.printf("leds: setting=%u glow=%s saver=%d 5V-output=%d\n", cfg.lights, cfg.glow == 2 ? "off" : "on", saving(),
             (int)M5.Power.getExtOutput());
  fxLight(0xFFFFFF, 3000);
}
