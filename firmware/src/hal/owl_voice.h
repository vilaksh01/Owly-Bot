// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly's voice: soft hoots made on the device, each with a buzz timed to the same beats.
#pragma once
#include <Arduino.h>

// Hello to Love are the owl's moods. Notify, Done and Urgent are what it says for an alert.
enum class OwlCall : uint8_t { Hello, Playful, Curious, Angry, Grumpy, Dizzy, Love, Notify, Done, Urgent, Count };
const uint32_t OWL_RATE = 22050;

// The sound, made the first time it is wanted and then kept. nullptr if there is no memory.
const int16_t* owlVoice(OwlCall call, size_t& samples);
// Fills on, off, on, ... milliseconds that fall with the hoots; returns how many.
int owlBuzz(OwlCall call, uint16_t* pattern, int most);
