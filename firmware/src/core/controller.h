// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Play mode's rules: what holding, flicking and pressing Owly sends as a game pad, and how its choices
// follow each other. No hardware here, so every object and every move is checked on a computer.
#pragma once
#include <stdint.h>

enum class PlayObject : uint8_t { Wheel, Board, Paddle, Cue, Runner, Plane, Mouse, COUNT };
// Saved by number. Keys is no longer offered: a keyboard that is always connected hides a phone's own.
enum class PlayOutput : uint8_t { Pad, Swipe, Mouse };
enum class Flick : uint8_t { None, Up, Down, Left, Right, SpinLeft, SpinRight, Hit };

struct PlayState {
  float steer = 0, tilt = 0;  // -1..1, right and forward are positive
  float power = 0;            // cue draw, 0..1
  float spin = 0;             // cue twist while drawing, -1..1
  bool drawing = false;       // the cue is being drawn back
  bool a = false, b = false;  // the right and the left key
  bool scroll = false;        // a finger on the scroll strip
  bool touch = false;         // a finger elsewhere on the screen: the third button
  Flick flick = Flick::None;
  uint32_t flickAt = 0;
};

const int PAD_REPORT = 6;

// How it is sent, so nobody has to choose. `noPad`: the other end ignores game pads, as an iPhone does.
PlayOutput playOutputFor(PlayObject o, bool noPad);
// A flick as a swipe: how far each report drags. False for a move a finger cannot make.
bool flickDrag(Flick f, int& dx, int& dy);
void padReport(const PlayState& s, PlayObject object, Flick now, uint8_t out[PAD_REPORT]);
