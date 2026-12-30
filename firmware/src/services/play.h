// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Play mode: Owly is a mouse, a game pad or a swiper for the selected computer or phone, over the
// everyday connection, so nothing restarts and nothing else disconnects.
#pragma once
#include <Arduino.h>

#include "core/play/controller.h"

const char* playObjectName(PlayObject o);
PlayObject playRecognise(const String& called);  // what a game is played with, from its name

bool playModeActive();
void playModeBoot();           // call once, before any Bluetooth: tidies up after older versions
void playModeSwitch(bool on);  // starts and stops playing

// Motion and touch to Bluetooth, about 100 times a second. inView: its screen is lit with nothing over it.
void playPoll(bool inView);
bool playConnected();
const PlayState& playState();

PlayObject playObject();
PlayOutput playOutput();  // follows the object and who is being controlled
String playGame();                     // "" until you name one
void playSetGame(const String& name);  // recognises it, or recalls what you chose before
void playSetObject(PlayObject o);
void playRecentre();
void playNextDevice();  // control the next connected computer or phone
void playTouch(bool down);  // a finger on the screen: the third button
// The mouse screen: the two buttons, the wheel's steps, and how far a finger moved on the pad.
void playMouse(bool left, bool right, int wheel, int dx, int dy);
void playClick();           // a tap on the pad
void playPull(bool down);   // the cue's Pull button
