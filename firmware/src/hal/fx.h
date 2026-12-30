// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>

#include "core/look/edge_light.h"
#include "hal/owl_voice.h"

// Sound, vibration and side lights. Call fxPoll() from loop(). Only a tap's tick blocks, briefly.
void fxBegin(void (*wake)());  // wake: lights the screen, for an alert
void fxScreen(bool lit);      // the screen went on or off: some lights show only while it is dark
void fxPoll();
void fxBuzzPoll();  // for long drawing, so that a buzz still stops on time

enum class Alert { Soft, Normal, Strong };
void alert(Alert level, uint32_t color = 0);  // also wakes the screen

void fxTap();                  // any touch that does something
void fxCall(OwlCall call, bool hushed = false);  // the owl speaks, and buzzes in time
bool fxBuzzing();              // the motor is running (it disturbs the motion sensor)
void fxAlarm(bool on);         // rings until told to stop, whatever the volume and quiet say
int fxRingtoneCount();
const char* fxRingtoneName(int i);
void fxRingtonePreview();      // the chosen one, once, at the alarm volume
void fxPage(int direction);    // swipe between screens
void fxDecision(bool allowed);
void fxConnect(bool on);
void fxBoot();                 // start-up chime and lights
void fxHoldAudio(bool held);   // the recorder or player owns the audio hardware
void fxCharge(int percent);    // the cable was connected
// For scripts and tools: a tone, a buzz, or the side lights held in one colour.
void fxTest(Stream& out);  // all side lights on for three seconds, measuring the current they draw
void fxTone(uint32_t hz, uint32_t ms);
void fxBuzz(uint32_t ms);
void fxLight(uint32_t rgb, uint32_t ms);  // 0 ms turns them off again
// The side lights as a torch, in the colour and strength of the settings. A battery saver dims it.
void fxTorch(bool on);
bool fxTorchOn();
void fxProgress(float done);              // how far Ambient::Focus has filled the bars

enum class Ambient { None, Working, Waiting, Unread, LowBattery, Recording, Focus, Music };
// How the lights and the motor answer something the owl feels: a short glow, and at most a tick.
void fxReact(int mood);  // a Mood from core/owl/owl_mind.h
// What the ring of light on the screen shows, so that it says the same as the side lights: its colours and when it began.
edge::Look fxEdge(edge::Hues& hues, uint32_t& since);
edge::Sound fxSound();  // what the microphone hears now, as a level and a beat
void fxFeel(int mood);  // the owl's mood, which the calm light shows
void fxShowEdge(edge::Look look, uint32_t colour, uint32_t ms = 0);  // 0 ms: until it ends by itself
void fxShow(edge::Look look, uint32_t ms);  // the ring and the side lights together, to try a look
void fxAmbient(Ambient mood);  // what the lights do while nothing else is playing
