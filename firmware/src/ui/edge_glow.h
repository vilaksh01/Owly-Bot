// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Draws the ring of light (core/look/edge_light.h) round whatever is on the screen. It keeps a copy of the pixels under
// the ring, so a frame is only the ring, a sixth of the screen, and the page is not drawn again.
#pragma once
#include <stdint.h>

void edgeGlowBegin();
void edgeGlowUnder(const uint16_t* pixels, int x, int y, int w, int h);  // what the page has here, before any light
void edgeGlowOver(uint16_t* pixels, int x, int y, int w, int h);         // adds the light, while there is any
// Moves the light on. `allowed`: nothing else is using the panel, and no battery saver is on. `steady`: on the cable, so
// a look that goes on may go on; otherwise it fades after a few seconds. Returns true when it drew on the panel.
bool edgeGlowPoll(uint32_t now, bool allowed, bool steady);
void edgeGlowDrop();  // the screen is going dark or belongs to something else: no light, and nothing to put back
bool edgeGlowing();
