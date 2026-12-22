// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Play mode: Owly becomes a motion controller. It restarts as a separate Bluetooth device,
// "Owly Play" (game pad, keyboard and mouse), with its own pairings, so nothing about your
// normal connections changes.
#pragma once
#include <Arduino.h>

enum class PlayObject : uint8_t { Wheel, Board, Paddle, Cue, Runner, Plane, Mouse, COUNT };
enum class PlayOutput : uint8_t { Pad, Keys, Swipe, Mouse, COUNT };
enum class Flick : uint8_t { None, Up, Down, Left, Right, SpinLeft, SpinRight, Hit };

struct PlayState {
  float steer = 0, tilt = 0;  // -1..1, right and forward are positive
  float power = 0;            // cue draw, 0..1
  bool a = false, b = false;  // the right and the left key
  bool scroll = false;        // a finger on the screen: tilting turns the wheel
  Flick flick = Flick::None;
  uint32_t flickAt = 0;
};

bool playModeActive();       // decided at start-up
void playModeBoot();         // call once, before any Bluetooth
void playModeSwitch(bool on);  // saves the choice and restarts

void playBegin();
void playPoll();  // motion to Bluetooth, about 100 times a second
bool playConnected();
const PlayState& playState();

PlayObject playObject();
PlayOutput playOutput();
String playGame();                       // "" until you name one
void playSetGame(const String& name);    // recognises it, or recalls what you chose before
void playSetObject(PlayObject o);
void playSetOutput(PlayOutput o);
void playRecentre();
void playTouch(bool down);               // a finger on the screen: the third button
const char* playObjectName(PlayObject o);
const char* playOutputName(PlayOutput o);
PlayObject playRecognise(const String& game);
